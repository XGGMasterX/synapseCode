#pragma once

#include "synapse/core/ipc/IIpcTransport.hpp"

#include <filesystem>
#include <memory>

namespace synapse::core::ipc {

std::unique_ptr<IIpcServer> createDefaultIpcServer();
std::unique_ptr<IIpcClient> createDefaultIpcClient();
std::filesystem::path defaultIpcEndpoint(const std::filesystem::path& workspaceRoot);

}
