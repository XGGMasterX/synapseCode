#pragma once

#include <functional>
#include <future>
#include <mutex>
#include <nlohmann/json.hpp>
#include <queue>

namespace synapse::core::ipc {

class MainThreadDispatcher {
public:
    nlohmann::json invokeSync(std::function<nlohmann::json()> task);
    void drain();
    void cancelAll();

private:
    struct PendingTask {
        std::function<nlohmann::json()> fn;
        std::promise<nlohmann::json> promise;
    };

    std::mutex mutex_;
    std::queue<PendingTask> queue_;
};

}
