#include "synapse/core/build/AsyncBuildService.hpp"
#include "synapse/core/events/Events.hpp"

namespace synapse::core::build {

AsyncBuildService::AsyncBuildService(
    const process::IProcessRunner& processRunner,
    const ToolchainDetectorRegistry& toolchainRegistry,
    project::WorkspaceService& workspaceService,
    events::IEventBus* eventBus)
    : processRunner_(processRunner),
      toolchainRegistry_(toolchainRegistry),
      workspaceService_(workspaceService),
      eventBus_(eventBus) {}

AsyncBuildService::~AsyncBuildService() {
    stop();
    joinWorker();
}

void AsyncBuildService::registerRunner(std::unique_ptr<IBuildRunner> runner) {
    if (runner) {
        runners_.push_back(std::move(runner));
    }
}

ToolchainInfo AsyncBuildService::detectToolchain() const {
    return toolchainRegistry_.detect(
        workspaceService_.projectRoot(),
        workspaceService_.metadata(),
        workspaceService_.config());
}

CommandPlan AsyncBuildService::planAction(BuildAction action) const {
    const auto& meta = workspaceService_.metadata();
    const auto toolchain = detectToolchain();
    for (const auto& runner : runners_) {
        if (runner->supports(meta.buildSystem)) {
            return runner->plan(action, workspaceService_.projectRoot(), meta, workspaceService_.config(), toolchain);
        }
    }
    CommandPlan invalid;
    invalid.error = "No build runner registered for build system: " + project::toString(meta.buildSystem);
    return invalid;
}

void AsyncBuildService::appendOutput(const std::string& chunk) {
    std::lock_guard<std::mutex> lock(mutex_);
    outputBuffer_.append(chunk);
    constexpr std::size_t kMaxBufferBytes = 256 * 1024;
    if (outputBuffer_.size() > kMaxBufferBytes) {
        outputBuffer_.erase(0, outputBuffer_.size() - kMaxBufferBytes);
    }
}

void AsyncBuildService::joinWorker() {
    if (worker_.joinable()) {
        worker_.join();
    }
}

bool AsyncBuildService::startAsync(BuildAction action) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (status_.running) {
            return false;
        }
    }
    joinWorker();

    const CommandPlan plan = planAction(action);
    const std::string actionName = toString(action);
    if (!plan.valid) {
        appendOutput("[error] " + plan.error + "\n");
        std::lock_guard<std::mutex> lock(mutex_);
        status_.hasCompleted = true;
        status_.lastExitCode = 1;
        status_.activeAction = actionName;
        return false;
    }

    cancelFlag_.store(false);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.running = true;
        status_.activeAction = actionName;
        status_.lastCommand = plan.displayCommand;
        status_.cancelled = false;
        outputBuffer_.append("\n$ " + plan.displayCommand + "\n");
    }

    if (eventBus_ != nullptr) {
        eventBus_->publish(events::BuildStartedEvent{actionName, plan.displayCommand});
    }

    worker_ = std::thread([this, plan, actionName]() {
        process::ProcessOptions opts;
        opts.workingDir = plan.workingDir;
        opts.envOverrides = plan.envOverrides;
        opts.lowPriority = true;

        const auto res = processRunner_.runStreaming(
            plan.args,
            opts,
            [this](const std::string& chunk, bool) { appendOutput(chunk); },
            &cancelFlag_);

        const bool wasCancelled = cancelFlag_.load();
        appendOutput(
            "\n[" + actionName + " " +
            (wasCancelled ? "cancelled" : (res.ok() ? "succeeded" : "failed (exit " + std::to_string(res.exitCode) + ")")) +
            "]\n");

        {
            std::lock_guard<std::mutex> lock(mutex_);
            status_.running = false;
            status_.hasCompleted = true;
            status_.lastExitCode = res.exitCode;
            status_.cancelled = wasCancelled;
        }

        if (eventBus_ != nullptr) {
            eventBus_->publish(events::BuildFinishedEvent{actionName, res.exitCode, wasCancelled});
        }
    });

    return true;
}

process::ProcessResult AsyncBuildService::runBlocking(BuildAction action) {
    const CommandPlan plan = planAction(action);
    if (!plan.valid) {
        return process::ProcessResult{1, {}, plan.error};
    }
    process::ProcessOptions opts;
    opts.workingDir = plan.workingDir;
    opts.envOverrides = plan.envOverrides;
    opts.lowPriority = true;
    return processRunner_.runStreaming(plan.args, opts, {}, nullptr);
}

void AsyncBuildService::stop() {
    cancelFlag_.store(true);
}

BuildStatusSnapshot AsyncBuildService::status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

std::string AsyncBuildService::outputLog() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return outputBuffer_;
}

void AsyncBuildService::clearOutput() {
    std::lock_guard<std::mutex> lock(mutex_);
    outputBuffer_.clear();
}

}
