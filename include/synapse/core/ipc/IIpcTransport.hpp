#pragma once

#include <filesystem>
#include <functional>
#include <nlohmann/json.hpp>
#include <optional>

namespace synapse::core::ipc {

using IpcRequestHandler = std::function<nlohmann::json(const nlohmann::json&)>;

class IIpcServer {
public:
    virtual ~IIpcServer() = default;

    virtual bool start(const std::filesystem::path& socketPath, IpcRequestHandler handler) = 0;
    virtual void stop() = 0;
    virtual bool isRunning() const noexcept = 0;
    virtual std::filesystem::path socketPath() const = 0;
};

class IIpcClient {
public:
    virtual ~IIpcClient() = default;

    virtual bool isServerAlive(const std::filesystem::path& socketPath) const = 0;
    virtual std::optional<nlohmann::json> sendRequest(
        const std::filesystem::path& socketPath,
        const nlohmann::json& request) const = 0;
};

}
