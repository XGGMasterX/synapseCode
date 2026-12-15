#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace synapse::core::process {

struct ProcessResult {
    int exitCode{-1};
    std::string stdOut;
    std::string stdErr;

    bool ok() const noexcept { return exitCode == 0; }
};

struct ProcessOptions {
    std::filesystem::path workingDir;
    std::string stdIn;
    std::unordered_map<std::string, std::string> envOverrides;
    bool lowPriority{false};
};

using OutputChunkCallback = std::function<void(const std::string& chunk, bool isStdErr)>;

class IProcessRunner {
public:
    virtual ~IProcessRunner() = default;

    virtual ProcessResult run(
        const std::vector<std::string>& args,
        const std::filesystem::path& workingDir = {},
        const std::string& stdIn = {}) const = 0;

    virtual ProcessResult runStreaming(
        const std::vector<std::string>& args,
        const ProcessOptions& options,
        const OutputChunkCallback& onOutput,
        const std::atomic<bool>* cancelFlag = nullptr) const = 0;
};

}
