#pragma once

#include <string>
#include <functional>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>

class Component;

// Define the callback signature. Every event can carry an optional JSON payload.
using EventCallback = std::function<void(const nlohmann::json&)>;

// Publish / subscribe by event name, with JSON payloads. A subscription can belong to a script.
class EventBus {
    public:
        // Subscribe to an event, returns a unique Listener ID (useful for unsubscribing).
        // With an owner, the subscription ends with UnsubscribeOwner, called when a script is released.
        // Without one, it ends at the next scene change.
        static uint64_t Subscribe(const std::string& eventName, EventCallback callback, const Component* owner = nullptr);

        // Remove a specific listener using its ID
        static void Unsubscribe(const std::string& eventName, uint64_t listenerId);

        // Remove every listener that belongs to the given component
        static void UnsubscribeOwner(const Component* owner);

        // Publish an event to all subscribers with an optional JSON payload
        static void Publish(const std::string& eventName, const nlohmann::json& payload = nlohmann::json::object());

        // Removes the listeners without an owner, or whose owner is not attached to a GameObject.
        // Called when the scene changes.
        static void ClearDetached();

        // Removes all listeners. Must be called before the Python interpreter stops.
        static void Clear();

    private:
        struct Listener {
            uint64_t id;
            EventCallback callback;
            const Component* owner;
        };

        // Removes the listeners that match the predicate
        template<typename Predicate>
        static void RemoveListeners(Predicate shouldRemove);

        // Stores a list of listeners for each event name
        static std::unordered_map<std::string, std::vector<Listener>> s_listeners;
        static uint64_t s_nextListenerId;
};
