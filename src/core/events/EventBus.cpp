#include "EventBus.hpp"
#include "scene/Component.hpp"
#include <algorithm>
#include <iostream>
#include <iterator>

// Static variables initialization
std::unordered_map<std::string, std::vector<EventBus::Listener>> EventBus::s_listeners;
uint64_t EventBus::s_nextListenerId = 1;

uint64_t EventBus::Subscribe(const std::string& eventName, EventCallback callback, const Component* owner) {
    uint64_t id = s_nextListenerId++;
    s_listeners[eventName].push_back({id, std::move(callback), owner});
    return id;
}

void EventBus::Unsubscribe(const std::string& eventName, uint64_t listenerId) {
    auto it = s_listeners.find(eventName);
    if (it != s_listeners.end()) {
        auto& listeners = it->second;
        // C++20 erase_if
        std::erase_if(listeners, [listenerId](const Listener& listener) {
            return listener.id == listenerId;
        });
    }
}

void EventBus::Publish(const std::string& eventName, const nlohmann::json& payload) {
    auto it = s_listeners.find(eventName);
    if (it != s_listeners.end()) {
        // IMPORTANT: We make a copy of the listeners list before iterating!
        // If a callback decides to Subscribe or Unsubscribe mid-loop, 
        // modifying the original vector would invalidate iterators and crash the engine.
        auto listenersCopy = it->second;
        for (const auto& listener : listenersCopy) {
            if (listener.callback) {
                listener.callback(payload);
            }
        }
    }
}

template<typename Predicate>
void EventBus::RemoveListeners(Predicate shouldRemove) {
    // Destroyed last: a callback holds Python objects, whose destructor may use the EventBus
    std::vector<Listener> removed;

    for (auto& [eventName, listeners] : s_listeners) {
        auto firstRemoved = std::stable_partition(listeners.begin(), listeners.end(),
            [&](const Listener& listener) { return !shouldRemove(listener); });

        std::move(firstRemoved, listeners.end(), std::back_inserter(removed));
        listeners.erase(firstRemoved, listeners.end());
    }
}

void EventBus::UnsubscribeOwner(const Component* owner) {
    RemoveListeners([owner](const Listener& listener) { return listener.owner == owner; });
}

void EventBus::ClearDetached() {
    RemoveListeners([](const Listener& listener) {
        return listener.owner == nullptr || listener.owner->owner == nullptr;
    });
}

void EventBus::Clear() {
    RemoveListeners([](const Listener&) { return true; });
}
