#pragma once

#include <any>
#include <cstdint>
#include <functional>
#include <typeindex>

namespace synapse::core::events {

using SubscriptionId = std::uint64_t;

class IEventBus {
public:
    virtual ~IEventBus() = default;

    template <typename TEvent>
    SubscriptionId subscribe(std::function<void(const TEvent&)> handler) {
        return subscribeRaw(
            std::type_index(typeid(TEvent)),
            [cb = std::move(handler)](const std::any& payload) {
                cb(std::any_cast<const TEvent&>(payload));
            });
    }

    template <typename TEvent>
    void publish(const TEvent& event) {
        publishRaw(std::type_index(typeid(TEvent)), std::any(event));
    }

    virtual void unsubscribe(SubscriptionId id) = 0;

protected:
    virtual SubscriptionId subscribeRaw(
        std::type_index type,
        std::function<void(const std::any&)> handler) = 0;

    virtual void publishRaw(std::type_index type, const std::any& payload) = 0;
};

}
