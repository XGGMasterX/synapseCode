#pragma once

#include "synapse/core/events/IEventBus.hpp"

#include <mutex>
#include <unordered_map>
#include <vector>

namespace synapse::core::events {

class EventBus final : public IEventBus {
public:
    void unsubscribe(SubscriptionId id) override;

protected:
    SubscriptionId subscribeRaw(
        std::type_index type,
        std::function<void(const std::any&)> handler) override;

    void publishRaw(std::type_index type, const std::any& payload) override;

private:
    struct Entry {
        SubscriptionId id;
        std::function<void(const std::any&)> handler;
    };

    std::mutex mutex_;
    SubscriptionId nextId_{1};
    std::unordered_map<std::type_index, std::vector<Entry>> subscribers_;
};

}
