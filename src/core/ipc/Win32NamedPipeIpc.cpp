#include "synapse/core/ipc/Win32NamedPipeIpc.hpp"
#include "synapse/core/ipc/LocalIpcFactory.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <array>
#include <cstdint>
#include <iomanip>
#include <sstream>

namespace synapse::core::ipc {

namespace {

std::string pipeNameForEndpoint(const std::filesystem::path& socketPath) {
    const std::string normalized = socketPath.generic_string();
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char ch : normalized) {
        hash ^= static_cast<std::uint64_t>(ch);
        hash *= 1099511628211ULL;
    }
    std::ostringstream ss;
    ss << "\\\\.\\pipe\\synapsecode-" << std::hex << std::setw(16) << std::setfill('0') << hash;
    return ss.str();
}

bool writeAllPipe(HANDLE handle, const std::string& data) {
    std::size_t total = 0;
    while (total < data.size()) {
        DWORD written = 0;
        const DWORD remaining = static_cast<DWORD>(data.size() - total);
        if (!::WriteFile(handle, data.data() + total, remaining, &written, nullptr) || written == 0) {
            return false;
        }
        total += static_cast<std::size_t>(written);
    }
    ::FlushFileBuffers(handle);
    return true;
}

std::optional<std::string> readLinePipe(HANDLE handle) {
    std::string line;
    std::array<char, 2048> buf{};
    for (;;) {
        DWORD bytesRead = 0;
        if (!::ReadFile(handle, buf.data(), static_cast<DWORD>(buf.size()), &bytesRead, nullptr) || bytesRead == 0) {
            return line.empty() ? std::nullopt : std::optional<std::string>(line);
        }
        for (DWORD i = 0; i < bytesRead; ++i) {
            if (buf[static_cast<std::size_t>(i)] == '\n') {
                return line;
            }
            line.push_back(buf[static_cast<std::size_t>(i)]);
        }
        if (line.size() > 2 * 1024 * 1024) {
            return std::nullopt;
        }
    }
}

}

std::unique_ptr<IIpcServer> createDefaultIpcServer() {
    return std::make_unique<Win32NamedPipeIpcServer>();
}

std::unique_ptr<IIpcClient> createDefaultIpcClient() {
    return std::make_unique<Win32NamedPipeIpcClient>();
}

std::filesystem::path defaultIpcEndpoint(const std::filesystem::path& workspaceRoot) {
    return Win32NamedPipeIpcServer::defaultSocketPath(workspaceRoot);
}

std::filesystem::path Win32NamedPipeIpcServer::defaultSocketPath(const std::filesystem::path& workspaceRoot) {
    return workspaceRoot / ".synapsecode" / "ipc.sock";
}

Win32NamedPipeIpcServer::~Win32NamedPipeIpcServer() {
    stop();
}

bool Win32NamedPipeIpcServer::start(const std::filesystem::path& socketPath, IpcRequestHandler handler) {
    stop();

    Win32NamedPipeIpcClient probe;
    if (probe.isServerAlive(socketPath)) {
        return false;
    }

    socketPath_ = socketPath;
    pipeName_ = pipeNameForEndpoint(socketPath);
    handler_ = std::move(handler);
    running_.store(true);
    thread_ = std::thread([this]() { serveLoop(); });
    return true;
}

void Win32NamedPipeIpcServer::stop() {
    if (!running_.exchange(false)) {
        if (thread_.joinable()) {
            thread_.join();
        }
        socketPath_.clear();
        pipeName_.clear();
        return;
    }

    if (!pipeName_.empty()) {
        HANDLE wake = ::CreateFileA(
            pipeName_.c_str(),
            GENERIC_READ | GENERIC_WRITE,
            0,
            nullptr,
            OPEN_EXISTING,
            0,
            nullptr);
        if (wake != INVALID_HANDLE_VALUE) {
            ::CloseHandle(wake);
        }
    }

    if (thread_.joinable()) {
        thread_.join();
    }
    socketPath_.clear();
    pipeName_.clear();
}

bool Win32NamedPipeIpcServer::isRunning() const noexcept {
    return running_.load();
}

std::filesystem::path Win32NamedPipeIpcServer::socketPath() const {
    return socketPath_;
}

void Win32NamedPipeIpcServer::serveLoop() {
    while (running_.load()) {
        HANDLE pipe = ::CreateNamedPipeA(
            pipeName_.c_str(),
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            65536,
            65536,
            0,
            nullptr);
        if (pipe == INVALID_HANDLE_VALUE) {
            ::Sleep(50);
            continue;
        }

        const BOOL connected = ::ConnectNamedPipe(pipe, nullptr)
                                   ? TRUE
                                   : (::GetLastError() == ERROR_PIPE_CONNECTED);
        if (!running_.load()) {
            ::CloseHandle(pipe);
            break;
        }
        if (connected) {
            if (const auto raw = readLinePipe(pipe); raw.has_value() && !raw->empty()) {
                nlohmann::json response;
                try {
                    const auto req = nlohmann::json::parse(*raw);
                    if (handler_) {
                        response = handler_(req);
                    } else {
                        response = {{"ok", false}, {"error", "No IPC handler registered"}};
                    }
                } catch (const nlohmann::json::exception& ex) {
                    response = {{"ok", false}, {"error", std::string("Invalid JSON: ") + ex.what()}};
                }
                writeAllPipe(pipe, response.dump() + "\n");
            }
            ::DisconnectNamedPipe(pipe);
        }
        ::CloseHandle(pipe);
    }
}

bool Win32NamedPipeIpcClient::isServerAlive(const std::filesystem::path& socketPath) const {
    const auto resp = sendRequest(socketPath, {{"method", "ping"}});
    return resp.has_value() && resp->value("ok", false);
}

std::optional<nlohmann::json> Win32NamedPipeIpcClient::sendRequest(
    const std::filesystem::path& socketPath,
    const nlohmann::json& request) const {
    const std::string pipeName = pipeNameForEndpoint(socketPath);
    if (!::WaitNamedPipeA(pipeName.c_str(), 200)) {
        return std::nullopt;
    }

    HANDLE pipe = ::CreateFileA(
        pipeName.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,
        nullptr,
        OPEN_EXISTING,
        0,
        nullptr);
    if (pipe == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    if (!writeAllPipe(pipe, request.dump() + "\n")) {
        ::CloseHandle(pipe);
        return std::nullopt;
    }

    const auto reply = readLinePipe(pipe);
    ::CloseHandle(pipe);
    if (!reply.has_value()) {
        return std::nullopt;
    }
    try {
        return nlohmann::json::parse(*reply);
    } catch (const nlohmann::json::exception&) {
        return std::nullopt;
    }
}

}
