#include "synapse/core/ipc/MainThreadDispatcher.hpp"

namespace synapse::core::ipc {

nlohmann::json MainThreadDispatcher::invokeSync(std::function<nlohmann::json()> task) {
    std::promise<nlohmann::json> promise;
    std::future<nlohmann::json> future = promise.get_future();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(PendingTask{std::move(task), std::move(promise)});
    }
    return future.get();
}

void MainThreadDispatcher::drain() {
    for (;;) {
        PendingTask current;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (queue_.empty()) {
                return;
            }
            current = std::move(queue_.front());
            queue_.pop();
        }
        try {
            current.promise.set_value(current.fn());
        } catch (const std::exception& ex) {
            current.promise.set_value(nlohmann::json{{"ok", false}, {"error", ex.what()}});
        } catch (...) {
            current.promise.set_value(nlohmann::json{{"ok", false}, {"error", "Unknown main-thread dispatch error"}});
        }
    }
}

void MainThreadDispatcher::cancelAll() {
    std::lock_guard<std::mutex> lock(mutex_);
    while (!queue_.empty()) {
        queue_.front().promise.set_value(nlohmann::json{{"ok", false}, {"error", "Server shutting down"}});
        queue_.pop();
    }
}

}
