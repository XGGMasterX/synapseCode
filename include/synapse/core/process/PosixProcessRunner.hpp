#pragma once

#include "synapse/core/process/IProcessRunner.hpp"

namespace synapse::core::process {

class PosixProcessRunner final : public IProcessRunner {
public:
    ProcessResult run(
        const std::vector<std::string>& args,
        const std::filesystem::path& workingDir = {},
        const std::string& stdIn = {}) const override;
};

}
