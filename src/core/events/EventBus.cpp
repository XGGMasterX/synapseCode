#include "synapse/core/events/EventBus.hpp"

#include <algorithm>

namespace synapse::core::events {

SubscriptionId EventBus::subscribeRaw(
    std::type_index type,
    std::function<void(const std::any&)> handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    const SubscriptionId id = nextId_++;
    subscribers_[type].push_back(Entry{id, std::move(handler)});
    return id;
}

void EventBus::unsubscribe(SubscriptionId id) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [type, entries] : subscribers_) {
        entries.erase(
            std::remove_if(entries.begin(), entries.end(),
                           [id](const Entry& entry) { return entry.id == id; }),
            entries.end());
    }
}

void EventBus::publishRaw(std::type_index type, const std::any& payload) {
    std::vector<std::function<void(const std::any&)>> snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = subscribers_.find(type);
        if (it == subscribers_.end()) {
            return;
        }
        snapshot.reserve(it->second.size());
        for (const auto& entry : it->second) {
            snapshot.push_back(entry.handler);
        }
    }
    for (const auto& handler : snapshot) {
        handler(payload);
    }
}

}
