#pragma once

#include "synapse/core/build/IBuildRunner.hpp"
#include "synapse/core/build/ToolchainDetectors.hpp"
#include "synapse/core/events/IEventBus.hpp"
#include "synapse/core/process/IProcessRunner.hpp"
#include "synapse/core/project/WorkspaceService.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace synapse::core::build {

struct BuildStatusSnapshot {
    bool running{false};
    std::string activeAction;
    std::string lastCommand;
    int lastExitCode{0};
    bool hasCompleted{false};
    bool cancelled{false};
};

class AsyncBuildService {
public:
    AsyncBuildService(
        const process::IProcessRunner& processRunner,
        const ToolchainDetectorRegistry& toolchainRegistry,
        project::WorkspaceService& workspaceService,
        events::IEventBus* eventBus = nullptr);
    ~AsyncBuildService();

    AsyncBuildService(const AsyncBuildService&) = delete;
    AsyncBuildService& operator=(const AsyncBuildService&) = delete;

    void registerRunner(std::unique_ptr<IBuildRunner> runner);

    ToolchainInfo detectToolchain() const;
    CommandPlan planAction(BuildAction action) const;

    bool startAsync(BuildAction action);
    process::ProcessResult runBlocking(BuildAction action);
    void stop();

    BuildStatusSnapshot status() const;
    std::string outputLog() const;
    void clearOutput();

private:
    void appendOutput(const std::string& chunk);
    void joinWorker();

    const process::IProcessRunner& processRunner_;
    const ToolchainDetectorRegistry& toolchainRegistry_;
    project::WorkspaceService& workspaceService_;
    events::IEventBus* eventBus_{nullptr};
    std::vector<std::unique_ptr<IBuildRunner>> runners_;

    mutable std::mutex mutex_;
    std::string outputBuffer_;
    BuildStatusSnapshot status_;
    std::atomic<bool> cancelFlag_{false};
    std::thread worker_;
};

}
