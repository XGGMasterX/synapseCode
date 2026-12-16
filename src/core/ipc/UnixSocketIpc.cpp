#include "synapse/core/ipc/UnixSocketIpc.hpp"
#include "synapse/core/ipc/LocalIpcFactory.hpp"

#include <array>
#include <cerrno>
#include <cstring>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

namespace synapse::core::ipc {

namespace {

bool fillUnixAddress(const std::filesystem::path& socketPath, sockaddr_un& addr) {
    std::memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    const std::string pathStr = socketPath.string();
    if (pathStr.size() >= sizeof(addr.sun_path)) {
        return false;
    }
    std::memcpy(addr.sun_path, pathStr.data(), pathStr.size() + 1);
    return true;
}

bool writeAll(int fd, const std::string& data) {
    std::size_t total = 0;
    while (total < data.size()) {
        const ssize_t n = ::send(fd, data.data() + total, data.size() - total, MSG_NOSIGNAL);
        if (n <= 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        total += static_cast<std::size_t>(n);
    }
    return true;
}

std::optional<std::string> readLine(int fd, int timeoutMs) {
    std::string line;
    std::array<char, 2048> buf{};
    for (;;) {
        struct pollfd pfd{};
        pfd.fd = fd;
        pfd.events = POLLIN;
        const int ready = ::poll(&pfd, 1, timeoutMs);
        if (ready <= 0) {
            if (ready < 0 && errno == EINTR) {
                continue;
            }
            return line.empty() ? std::nullopt : std::optional<std::string>(line);
        }
        const ssize_t n = ::recv(fd, buf.data(), buf.size(), 0);
        if (n <= 0) {
            return line.empty() ? std::nullopt : std::optional<std::string>(line);
        }
        for (ssize_t i = 0; i < n; ++i) {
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
    return std::make_unique<UnixSocketIpcServer>();
}

std::unique_ptr<IIpcClient> createDefaultIpcClient() {
    return std::make_unique<UnixSocketIpcClient>();
}

std::filesystem::path defaultIpcEndpoint(const std::filesystem::path& workspaceRoot) {
    return UnixSocketIpcServer::defaultSocketPath(workspaceRoot);
}

std::filesystem::path UnixSocketIpcServer::defaultSocketPath(const std::filesystem::path& workspaceRoot) {
    return workspaceRoot / ".synapsecode" / "ipc.sock";
}

UnixSocketIpcServer::~UnixSocketIpcServer() {
    stop();
}

bool UnixSocketIpcServer::start(const std::filesystem::path& socketPath, IpcRequestHandler handler) {
    stop();

    if (socketPath.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(socketPath.parent_path(), ec);
    }

    sockaddr_un addr{};
    if (!fillUnixAddress(socketPath, addr)) {
        return false;
    }

    UnixSocketIpcClient probe;
    if (probe.isServerAlive(socketPath)) {
        return false;
    }
    ::unlink(socketPath.c_str());

    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        return false;
    }

    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        ::close(fd);
        return false;
    }
    ::chmod(socketPath.c_str(), 0600);

    if (::listen(fd, 16) != 0) {
        ::close(fd);
        ::unlink(socketPath.c_str());
        return false;
    }

    socketPath_ = socketPath;
    handler_ = std::move(handler);
    listenFd_ = fd;
    running_.store(true);
    thread_ = std::thread([this]() { serveLoop(); });
    return true;
}

void UnixSocketIpcServer::stop() {
    running_.store(false);
    if (listenFd_ >= 0) {
        ::shutdown(listenFd_, SHUT_RDWR);
    }
    if (thread_.joinable()) {
        thread_.join();
    }
    if (listenFd_ >= 0) {
        ::close(listenFd_);
        listenFd_ = -1;
    }
    if (!socketPath_.empty()) {
        ::unlink(socketPath_.c_str());
        socketPath_.clear();
    }
}

bool UnixSocketIpcServer::isRunning() const noexcept {
    return running_.load();
}

std::filesystem::path UnixSocketIpcServer::socketPath() const {
    return socketPath_;
}

void UnixSocketIpcServer::serveLoop() {
    while (running_.load()) {
        struct pollfd pfd{};
        pfd.fd = listenFd_;
        pfd.events = POLLIN;
        const int ready = ::poll(&pfd, 1, 100);
        if (ready <= 0) {
            continue;
        }
        if (!(pfd.revents & POLLIN)) {
            continue;
        }
        const int clientFd = ::accept(listenFd_, nullptr, nullptr);
        if (clientFd < 0) {
            continue;
        }
        handleClient(clientFd);
        ::close(clientFd);
    }
}

void UnixSocketIpcServer::handleClient(int clientFd) {
    const auto raw = readLine(clientFd, 3000);
    if (!raw.has_value() || raw->empty()) {
        return;
    }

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

    writeAll(clientFd, response.dump() + "\n");
}

bool UnixSocketIpcClient::isServerAlive(const std::filesystem::path& socketPath) const {
    const auto resp = sendRequest(socketPath, {{"method", "ping"}});
    return resp.has_value() && resp->value("ok", false);
}

std::optional<nlohmann::json> UnixSocketIpcClient::sendRequest(
    const std::filesystem::path& socketPath,
    const nlohmann::json& request) const {
    sockaddr_un addr{};
    if (!fillUnixAddress(socketPath, addr)) {
        return std::nullopt;
    }

    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        return std::nullopt;
    }

    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        ::close(fd);
        return std::nullopt;
    }

    if (!writeAll(fd, request.dump() + "\n")) {
        ::close(fd);
        return std::nullopt;
    }

    const auto reply = readLine(fd, 15000);
    ::close(fd);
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
