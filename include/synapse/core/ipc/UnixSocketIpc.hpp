#pragma once

#include "synapse/core/ipc/IIpcTransport.hpp"

#include <atomic>
#include <thread>

namespace synapse::core::ipc {

class UnixSocketIpcServer final : public IIpcServer {
public:
    UnixSocketIpcServer() = default;
    ~UnixSocketIpcServer() override;

    UnixSocketIpcServer(const UnixSocketIpcServer&) = delete;
    UnixSocketIpcServer& operator=(const UnixSocketIpcServer&) = delete;

    bool start(const std::filesystem::path& socketPath, IpcRequestHandler handler) override;
    void stop() override;
    bool isRunning() const noexcept override;
    std::filesystem::path socketPath() const override;

    static std::filesystem::path defaultSocketPath(const std::filesystem::path& workspaceRoot);

private:
    void serveLoop();
    void handleClient(int clientFd);

    std::filesystem::path socketPath_;
    IpcRequestHandler handler_;
    int listenFd_{-1};
    std::atomic<bool> running_{false};
    std::thread thread_;
};

class UnixSocketIpcClient final : public IIpcClient {
public:
    bool isServerAlive(const std::filesystem::path& socketPath) const override;
    std::optional<nlohmann::json> sendRequest(
        const std::filesystem::path& socketPath,
        const nlohmann::json& request) const override;
};

}
