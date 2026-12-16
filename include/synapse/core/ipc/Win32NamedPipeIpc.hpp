#pragma once

#include "synapse/core/ipc/IIpcTransport.hpp"

#include <atomic>
#include <string>
#include <thread>

namespace synapse::core::ipc {

class Win32NamedPipeIpcServer final : public IIpcServer {
public:
    Win32NamedPipeIpcServer() = default;
    ~Win32NamedPipeIpcServer() override;

    Win32NamedPipeIpcServer(const Win32NamedPipeIpcServer&) = delete;
    Win32NamedPipeIpcServer& operator=(const Win32NamedPipeIpcServer&) = delete;

    bool start(const std::filesystem::path& socketPath, IpcRequestHandler handler) override;
    void stop() override;
    bool isRunning() const noexcept override;
    std::filesystem::path socketPath() const override;

    static std::filesystem::path defaultSocketPath(const std::filesystem::path& workspaceRoot);

private:
    void serveLoop();

    std::filesystem::path socketPath_;
    std::string pipeName_;
    IpcRequestHandler handler_;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

class Win32NamedPipeIpcClient final : public IIpcClient {
public:
    bool isServerAlive(const std::filesystem::path& socketPath) const override;
    std::optional<nlohmann::json> sendRequest(
        const std::filesystem::path& socketPath,
        const nlohmann::json& request) const override;
};

}
