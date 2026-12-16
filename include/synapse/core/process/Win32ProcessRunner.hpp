#pragma once

#include "synapse/core/process/IProcessRunner.hpp"

#include <memory>

namespace synapse::core::process {

class Win32ProcessRunner final : public IProcessRunner {
public:
    ProcessResult run(
        const std::vector<std::string>& args,
        const std::filesystem::path& workingDir = {},
        const std::string& stdIn = {}) const override;

    ProcessResult runStreaming(
        const std::vector<std::string>& args,
        const ProcessOptions& options,
        const OutputChunkCallback& onOutput,
        const std::atomic<bool>* cancelFlag = nullptr) const override;
};

std::unique_ptr<IProcessRunner> createDefaultProcessRunner();

}
