#pragma once

#include <vector>
#include <memory>
#include <string>
#include <iostream>
#include <algorithm>
#include <utility>
#include "Component.hpp"

// Named and tagged node of the hierarchy. Owns its components and forwards events to them.
class GameObject {
    public:
        std::string name;

        // Tag used to group and identify objects (e.g., "Enemy", "Player", "Projectile")
        std::string tag = "Untagged";

        // Unique identifier for serialization and scene references
        uint64_t id;

        // Stores the parent ID loaded from JSON until the Scene links them
        uint64_t pendingParentId = 0;

        // Controls visibility and logic updates
        bool isActive = true;

        // Set by the Scene on the objects of the persistent scene. Not serialized.
        bool isPersistent = false;

        GameObject(const std::string& name);
        ~GameObject();

        GameObject(const GameObject&) = delete;
        GameObject& operator=(const GameObject&) = delete;

        // Marks the GameObject to be destroyed at the end of the frame
        void Destroy() {
            m_pendingDestroy = true;

            // Cascade destruction to all children
            for (auto* child : children) {
                if (child) {
                    child->Destroy();
                }
            }
        }

        // Checks if the GameObject is scheduled for destruction
        bool IsPendingDestroy() const {
            return m_pendingDestroy;
        }

        // Checks if this object AND all its parents are active
        bool IsActiveInHierarchy() const {
            if (!isActive) return false;
            if (parent != nullptr) return parent->IsActiveInHierarchy();
            return true;
        }

        // Checks if this object survives a scene change: it only has to come from
        // the persistent scene, or to be attached to an object that does
        bool IsPersistentInHierarchy() const {
            if (isPersistent) return true;
            return parent != nullptr && parent->IsPersistentInHierarchy();
        }
        
        // Moves this object and all its descendants to the persistent scene, or out of it
        void SetPersistentInHierarchy(bool persistent);

        // Generates a completely new ID (Useful when instantiating Prefabs!)
        void RegenerateID();

#pragma region Hierarchy Methods
        
        // Assigns a new parent to this GameObject
        void SetParent(GameObject* newParent);

        // Assigns a new parent, and takes the given position among its children
        void SetParentAt(GameObject* newParent, size_t childIndex);

        // Returns the position of this object among the children of its parent (0 without a parent)
        size_t GetChildIndex() const;

        // Checks if this object is the given one, or one of its descendants
        bool IsInHierarchyOf(const GameObject* root) const;

        // Returns the current parent
        GameObject* GetParent() const { return parent; }

        // Returns the list of children
        const std::vector<GameObject*>& GetChildren() const { return children; }

        // Recursively searches for a child GameObject by its exact name
        GameObject* GetChildByName(const std::string& targetName) {
            // Step 1: Check direct children first for optimal performance
            for (GameObject* child : children) {
                if (child != nullptr && child->name == targetName) {
                    return child;
                }
            }

            // Step 2: If not found, recursively search deeper in the hierarchy
            for (GameObject* child : children) {
                if (child != nullptr) {
                    GameObject* found = child->GetChildByName(targetName);
                    if (found != nullptr) {
                        return found;
                    }
                }
            }

            // Return nullptr if the child doesn't exist in this branch
            return nullptr;
        }

        // Internal helper to add a child (usually called by SetParent)
        void AddChild(GameObject* child);

        // Internal helper to remove a child (usually called by SetParent)
        void RemoveChild(GameObject* child);

#pragma endregion

#pragma region Lifecycle and Components
        // Starts the components. Does nothing if the object has already started.
        void Start() {
            if (m_isStarted) return;
            m_isStarted = true;

            // A script can add components while it starts: AddComponent starts them itself
            const size_t count = components.size();
            for (size_t i = 0; i < count; ++i) {
                components[i]->Start();
            }
        }

        // Iterate through all components and call their update methods
        void Update(float deltaTime) {
            for (auto& component : components) {
                component->Update(deltaTime);
            }
        }

        // Iterate through all components before each physics step
        void FixedUpdate(float fixedDeltaTime) {
            for (auto& component : components) {
                component->FixedUpdate(fixedDeltaTime);
            }
        }

        // Iterate through all components once the physics steps of the frame are done
        void LateUpdate(float deltaTime) {
            for (auto& component : components) {
                component->LateUpdate(deltaTime);
            }
        }

        // Iterate through all components and call their render methods
        void Render() {
            for (auto& component : components) {
                component->Render();
            }
        }

        // Iterate and call HUD render methods
        void RenderHUD() {
            for (auto& component : components) {
                component->RenderHUD();
            }
        }

        // Relays the collision event to all attached components
        void OnCollision(const Collision2D& collision) {
            for (auto& component : components) {
                component->OnCollision(collision);
            }
        }

        void OnAnimationEvent(const std::string& eventName) {
            for (auto& component : components) {
                component->OnAnimationEvent(eventName);
            }
        }

        // Relays the GUI click event to all attached components
        void OnGUIClick(const std::string& buttonName) {
            for (auto& component : components) {
                component->OnGUIClick(buttonName);
            }
        }

        // Detaches a component without destroying it, and gives its position in the list.
        // Returns null if the component does not belong to this GameObject.
        // If the caller drops the result, the component is destroyed after being detached:
        // its destructor may run Python code that calls GetComponent, which must never find it.
        std::unique_ptr<Component> ExtractComponent(Component* target, size_t& index) {
            auto it = std::find_if(components.begin(), components.end(),
                [target](const std::unique_ptr<Component>& comp) {
                    return comp.get() == target;
                });

            if (it == components.end()) return nullptr;

            index = static_cast<size_t>(it - components.begin());

            std::unique_ptr<Component> extracted = std::move(*it);
            components.erase(it);
            InvalidateComponentCache();

            return extracted;
        }

        // Puts an extracted component back at its position. Start() is not called again.
        void InsertComponent(std::unique_ptr<Component> component, size_t index) {
            if (!component) return;

            component->owner = this;

            // The list may have become shorter in the meantime
            index = std::min(index, components.size());
            components.insert(components.begin() + index, std::move(component));
            InvalidateComponentCache();
        }

        // Template method to dynamically add any component type to this GameObject
        // Args&& allows passing constructor arguments directly
        template<typename T, typename... Args>
        T* AddComponent(Args&&... args) {
            // Create the component using modern C++ memory management
            auto newComponent = std::make_unique<T>(std::forward<Args>(args)...);
            
            // Link the component back to this GameObject
            newComponent->owner = this;
            
            // Keep a raw pointer to return to the user
            T* rawPointer = newComponent.get();
            
            // Transfer ownership to the vector
            components.push_back(std::move(newComponent));
            
            // Must happen before Start(), which often looks for sibling components
            InvalidateComponentCache();

            // Trigger the start lifecycle method.
            // A component being loaded has no data yet: GameObject::Start() will start it.
            if (!m_isLoading) rawPointer->Start();
            
            return rawPointer;
        }

        // Template method to find and retrieve a component by its type (exact type or base class).
        // The result is cached per requested type, including "not found".
        // Main thread only: a lookup may write to the cache.
        template<typename T>
        T* GetComponent() {
            const void* typeKey = &s_typeKey<T>;

            for (const CachedLookup& lookup : m_lookupCache) {
                if (lookup.typeKey == typeKey) {
                    return static_cast<T*>(lookup.component);
                }
            }

            // First lookup for this type since the component list last changed
            T* result = nullptr;
            for (auto& component : components) {
                // dynamic_cast checks at runtime if the component is of type T
                if (T* target = dynamic_cast<T*>(component.get())) {
                    result = target;
                    break;
                }
            }

            m_lookupCache.push_back({ typeKey, result });
            return result; // Null if the component is not found
        }

        // Access to components for the Editor
        // Returns a constant reference to the components list
        const std::vector<std::unique_ptr<Component>>& GetAllComponents() const {
            return components;
        }

        template <typename T>
        std::vector<T*> GetComponents() {
            std::vector<T*> result;
            for (auto& comp : components) {
                T* casted = dynamic_cast<T*>(comp.get());
                if (casted) {
                    result.push_back(casted);
                }
            }
            
            return result;
        }

#pragma endregion

        nlohmann::json Serialize() const;

        // Reconstructs the GameObject and all its components from a JSON object
        void Deserialize(const nlohmann::json& j);

    private:
        // Helper to generate random 64-bit integers
        static uint64_t GenerateID();

        // One cached GetComponent result
        struct CachedLookup {
            const void* typeKey;
            void* component; // Always converted from a T*, null if the lookup found nothing
        };

        // One variable per requested type: its address identifies the type.
        // Not const, so that the linker can never merge two of them.
        template<typename T>
        inline static char s_typeKey = 0;

        // Must be called every time the component list changes
        void InvalidateComponentCache() { m_lookupCache.clear(); }

        // Detaches all components, then destroys them
        void ClearComponents();

        // A linear scan over a few entries is faster than hashing here
        std::vector<CachedLookup> m_lookupCache;

        // We use unique_ptr so components are automatically destroyed when the GameObject dies
        std::vector<std::unique_ptr<Component>> components;

        // Hierarchy Data
        // We use raw pointers because the Scene still owns the GameObjects via unique_ptr
        GameObject* parent;
        std::vector<GameObject*> children;

        // Start() runs only once, even if the scene changes
        bool m_isStarted = false;

        // True while Deserialize creates a component
        bool m_isLoading = false;

        // The death flag
        bool m_pendingDestroy = false;
};
