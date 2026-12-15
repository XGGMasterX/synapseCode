#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace synapse::core::process {

struct ProcessResult {
    int exitCode{-1};
    std::string stdOut;
    std::string stdErr;

    bool ok() const noexcept { return exitCode == 0; }
};

class IProcessRunner {
public:
    virtual ~IProcessRunner() = default;

    virtual ProcessResult run(
        const std::vector<std::string>& args,
        const std::filesystem::path& workingDir = {},
        const std::string& stdIn = {}) const = 0;
};

}
