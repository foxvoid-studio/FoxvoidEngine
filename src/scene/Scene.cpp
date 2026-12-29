#include "Scene.hpp"

// Standard library includes
#include <fstream>
#include <iostream>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

// Engine includes
#include "ComponentRegistry.hpp"
#include "math/Transform2d.hpp"
#include "physics/PhysicsEngine.hpp"
#include "physics/RigidBody2d.hpp"
#include "graphics/renderers/ShapeRenderer.hpp"
#include "graphics/renderers/SpriteRenderer.hpp"
#include "graphics/renderers/SpriteSheetRenderer.hpp"
#include "graphics/animation/Animation2d.hpp"
#include "graphics/animation/Animator2d.hpp"
#include "graphics/Camera2d.hpp"
#include "scripting/ScriptComponent.hpp"
#include "scripting/ScriptBindings.hpp"
#include "ui/core/Mask.hpp"
#include "ui/core/RectTransform.hpp"
#include "core/assets/AssetRegistry.hpp"
#include "core/utils/ProjectSettings.hpp"
#include "core/events/EventBus.hpp"

#ifndef STANDALONE_MODE
#include "editor/commands/CommandHistory.hpp"
#endif

namespace {
    // Longest time simulated in one frame, in seconds. Below 12 FPS the physics slows down
    // instead of running more and more steps to catch up.
    constexpr float MAX_SIMULATED_TIME = 1.0f / 12.0f;

    // A GameObject with its Z-Index, read once so that sorting never calls GetComponent
    struct SortEntry {
        int zIndex;
        GameObject* object;
    };

    // Lists the active GameObjects with their Z-Index, in creation order
    std::vector<SortEntry> CollectActiveObjects(const std::vector<std::unique_ptr<GameObject>>& gameObjects, bool includePersistent) {
        std::vector<SortEntry> entries;
        entries.reserve(gameObjects.size());

        for (const auto& go : gameObjects) {
            if (!go->IsActiveInHierarchy()) continue;
            if (!includePersistent && go->IsPersistentInHierarchy()) continue;

            auto transform = go->GetComponent<Transform2d>();
            entries.push_back({ transform ? transform->zIndex : 0, go.get() });
        }

        return entries;
    }

    // While it exists, the rigid bodies are placed at their displayed position, between the last two
    // physics steps. The destructor puts back the simulated positions.
    class InterpolationScope {
        public:
            InterpolationScope(const std::vector<std::unique_ptr<GameObject>>& gameObjects, float alpha) {
                for (const auto& go : gameObjects) {
                    if (!go->IsActiveInHierarchy()) continue;

                    auto rb = go->GetComponent<RigidBody2d>();
                    auto transform = go->GetComponent<Transform2d>();
                    if (!rb || !transform) continue;

                    Vector2 simulated = transform->position;
                    Vector2 displayed = rb->GetDisplayedPosition(simulated, alpha);
                    if (IsSamePosition(simulated, displayed)) continue;

                    transform->position = displayed;
                    m_entries.push_back({ go.get(), simulated, displayed });
                }
            }

            ~InterpolationScope() {
                for (const Entry& entry : m_entries) {
                    // Look the component up again: a script may have removed it in the meantime
                    auto transform = entry.object->GetComponent<Transform2d>();

                    // If a script moved the object, its position wins
                    if (transform && IsSamePosition(transform->position, entry.displayed)) {
                        transform->position = entry.simulated;
                    }
                }
            }

            InterpolationScope(const InterpolationScope&) = delete;
            InterpolationScope& operator=(const InterpolationScope&) = delete;

        private:
            struct Entry {
                GameObject* object;
                Vector2 simulated;
                Vector2 displayed;
            };

            // Exact comparison on purpose: it detects whether anything wrote to the position
            static bool IsSamePosition(Vector2 a, Vector2 b) {
                return a.x == b.x && a.y == b.y;
            }

            std::vector<Entry> m_entries;
    };


    // Reads a scene file from data.pak or from the disk. Returns false on failure.
    bool ReadSceneFile(const std::string& filepath, nlohmann::json& result) {
        try {
            if (AssetRegistry::IsPacked()) {
                std::vector<unsigned char> fileData = AssetRegistry::GetFileData(filepath);
                if (fileData.empty()) {
                    std::cerr << "[Scene] Failed to load file from VFS: " << filepath << std::endl;
                    return false;
                }
                result = nlohmann::json::parse(fileData.begin(), fileData.end());
            } else {
                std::ifstream file(filepath);
                if (!file.is_open()) {
                    std::cerr << "[Scene] Failed to open file for loading: " << filepath << std::endl;
                    return false;
                }
                file >> result;
            }
        } catch (const nlohmann::json::parse_error& e) {
            std::cerr << "[Scene] JSON parsing error in " << filepath << ":\n" << e.what() << std::endl;
            return false;
        }
        return true;
    }

    // Writes a serialized scene to the disk. Returns false on failure.
    bool WriteSceneFile(const nlohmann::json& j, const std::string& filepath) {
        std::string content;
        try {
            // Before opening the file, which empties it.
            // dump(4) adds an indentation of 4 spaces for readability
            content = j.dump(4);
        } catch (const nlohmann::json::exception& e) {
            std::cerr << "[Scene] Failed to serialize the scene: " << e.what() << std::endl;
            return false;
        }

        std::ofstream file(filepath);
        if (!file.is_open()) {
            std::cerr << "[Scene] Failed to open file for saving: " << filepath << std::endl;
            return false;
        }

        // Closing writes the end of the content, so it can fail too (full disk)
        file << content;
        file.close();
        if (!file) {
            std::cerr << "[Scene] Failed to write file: " << filepath << std::endl;
            return false;
        }

        std::cout << "[Scene] Successfully saved to: " << filepath << std::endl;
        return true;
    }
}

// Factory method to create a new GameObject inside this scene
GameObject* Scene::CreateGameObject(const std::string& name) {
    auto go = std::make_unique<GameObject>(name);
    GameObject* ptr = go.get();
    
    // Instead of pushing to the main list directly and crashing the current loop,
    // we put the new object in a waiting room (pending objects).
    m_pendingObjects.push_back(std::move(go));

    return ptr;
}

void Scene::Start() {
    m_isRunning = true;
    ResetFixedTime();

    for (auto& go : m_gameObjects) {
        go->Start();
    }

    // Starts the objects created by the scripts above
    Flush();
}

// Runs one frame of game logic
void Scene::Update(float deltaTime) {
    // Update all objects
    for (auto& go : m_gameObjects) {
        if (!go->IsActiveInHierarchy()) continue;
        
        go->Update(deltaTime);
    }

    // Run as many physics steps as the elapsed time requires (possibly none)
    const float fixedDeltaTime = 1.0f / ProjectSettings::GetPhysicsFixedRate();
    m_fixedAccumulator += std::min(deltaTime, MAX_SIMULATED_TIME);

    while (m_fixedAccumulator >= fixedDeltaTime) {
        FixedUpdate(fixedDeltaTime);
        m_fixedAccumulator -= fixedDeltaTime;
    }

    m_interpolationAlpha = m_fixedAccumulator / fixedDeltaTime;

    // Cameras must follow the displayed positions, otherwise their targets would jitter on screen
    InterpolationScope interpolation(m_gameObjects, m_interpolationAlpha);

    for (auto& go : m_gameObjects) {
        if (go->IsPendingDestroy() || !go->IsActiveInHierarchy()) continue;

        go->LateUpdate(deltaTime);
    }
}

// Runs FixedUpdate on every object, then one physics step
void Scene::FixedUpdate(float fixedDeltaTime) {
    // Remember where the bodies are before the scripts move them:
    // the motion of a kinematic body in FixedUpdate has to be interpolated
    for (auto& go : m_gameObjects) {
        auto rb = go->GetComponent<RigidBody2d>();
        auto transform = go->GetComponent<Transform2d>();
        if (rb && transform) rb->BeginStep(transform->position);
    }

    for (auto& go : m_gameObjects) {
        // An object destroyed by a previous step of this frame is still in the list
        if (go->IsPendingDestroy() || !go->IsActiveInHierarchy()) continue;

        go->FixedUpdate(fixedDeltaTime);
    }

    // A dynamic body only moves through its velocity. If a script wrote its position,
    // it is a teleportation: start again from there, so that it is not interpolated.
    for (auto& go : m_gameObjects) {
        auto rb = go->GetComponent<RigidBody2d>();
        auto transform = go->GetComponent<Transform2d>();
        if (rb && transform && !rb->isKinematic) rb->BeginStep(transform->position);
    }

    PhysicsEngine::Step(*this, fixedDeltaTime);
}

// Drops the simulation time that is waiting for a physics step
void Scene::ResetFixedTime() {
    m_fixedAccumulator = 0.0f;
    m_interpolationAlpha = 1.0f;
}

// Memory management separated from game logic
// Safely adds pending objects and removes destroyed ones
void Scene::Flush() {
    // GARBAGE COLLECTION (Deferred Destruction)
    std::erase_if(m_gameObjects, [](const std::unique_ptr<GameObject>& go) {
        return go->IsPendingDestroy();
    });

    // SECURE NEW OBJECT MANAGEMENT
    // We use a 'while' loop because a call to Start() might instantiate NEW objects!
    while (!m_pendingObjects.empty()) {
        
        // Transfer pending objects to a temporary local list
        std::vector<std::unique_ptr<GameObject>> tempPending;
        tempPending.swap(m_pendingObjects); // m_pendingObjects is now empty

        for (auto& newGo : tempPending) {
            // Only call Start() if the game is in "Play" mode
            if (m_isRunning) {
                newGo->Start();
            }
            
            // Integrate the object into the official scene, after the objects of the same kind
            const size_t index = newGo->isPersistent ? GetPersistentEnd() : m_gameObjects.size();
            m_gameObjects.insert(m_gameObjects.begin() + index, std::move(newGo));
        }
    }
}

// Triggers the render loop for all GameObjects in the scene based on Z-Index
void Scene::Render(bool showPersistent) {
    InterpolationScope interpolation(m_gameObjects, m_interpolationAlpha);

    std::vector<SortEntry> renderList = CollectActiveObjects(m_gameObjects, showPersistent);

    // Sort the list by Z-Index (Ascending: lower Z is drawn first, higher Z is drawn on top)
    // std::stable_sort is crucial here: it preserves the creation order for objects that have the SAME Z-Index
    std::stable_sort(renderList.begin(), renderList.end(), [](const SortEntry& a, const SortEntry& b) {
        return a.zIndex < b.zIndex;
    });

    // Render the sorted list
    for (const SortEntry& entry : renderList) {
        entry.object->Render();
    }
}

void Scene::RenderHUD(bool showPersistent) {
    // The persistent HUD is drawn last, above the one of the current scene
    for (bool persistentPass : { false, true }) {
        if (persistentPass && !showPersistent) continue;
        for (auto& go : m_gameObjects) {
            if (go->GetParent() == nullptr && go->isPersistent == persistentPass && go->IsActiveInHierarchy()) {
                RenderHUDHierarchical(go.get());
            }
        }
    }
}

// Destroys every object, persistent ones included
void Scene::Clear() {
    m_isRunning = false;
    ResetFixedTime();

#ifndef STANDALONE_MODE
    CommandHistory::Clear();
#endif

    m_gameObjects.clear();
    m_pendingObjects.clear();
}

// Destroys every object except the persistent ones
void Scene::ClearCurrentScene() {
    // Start() will start the new objects, once they all exist
    m_isRunning = false;
    ResetFixedTime();

#ifndef STANDALONE_MODE
    CommandHistory::Clear();
#endif

    // Sort the objects first and destroy them after: a script destructor may search the scene
    std::vector<std::unique_ptr<GameObject>> removed;
    for (auto* objects : { &m_gameObjects, &m_pendingObjects }) {
        std::vector<std::unique_ptr<GameObject>> kept;
        for (auto& go : *objects) {
            (go->IsPersistentInHierarchy() ? kept : removed).push_back(std::move(go));
        }
        objects->swap(kept);
    }
    removed.clear();

    // Before the creation of the new scripts, which may subscribe in their constructor
    EventBus::ClearDetached();
}

// Saves the objects of the current scene, without the persistent ones
bool Scene::SaveToFile(const std::string& filepath) const {
    return WriteSceneFile(Serialize(), filepath);
}

// Saves the persistent objects only
bool Scene::SavePersistentToFile(const std::string& filepath) const {
    return WriteSceneFile(SerializePersistent(), filepath);
}

// Replaces every object, persistent ones included, with the content of a scene file
bool Scene::LoadFromFile(const std::string& filepath) {
    nlohmann::json j;
    if (!ReadSceneFile(filepath, j)) return false;

    Deserialize(j);
    std::cout << "[Scene] Successfully loaded from: " << filepath << std::endl;
    return true;
}

// Replaces every object except the persistent ones
bool Scene::ChangeScene(const std::string& filepath) {
    nlohmann::json j;
    if (!ReadSceneFile(filepath, j)) return false;

    ClearCurrentScene();
    CreateObjects(j);
    Flush();

    std::cout << "[Scene] Changed to: " << filepath << std::endl;
    return true;
}

// Adds the objects of a scene file as persistent objects, before the existing ones
bool Scene::AddPersistentObjects(const std::string& filepath) {
    nlohmann::json j;
    if (!ReadSceneFile(filepath, j)) return false;

    DeserializePersistent(j);
    std::cout << "[Scene] Loaded persistent objects from: " << filepath << std::endl;
    return true;
}

// Serializes the objects of the current scene, without the persistent ones
nlohmann::json Scene::Serialize() const {
    return SerializeObjects(false);
}

// Serializes the persistent objects only
nlohmann::json Scene::SerializePersistent() const {
    return SerializeObjects(true);
}

// Serializes the objects that are persistent, or the ones that are not
nlohmann::json Scene::SerializeObjects(bool persistent) const {
    nlohmann::json j;
    j["gameObjects"] = nlohmann::json::array();
    for (const auto& go : m_gameObjects) {
        if (go->IsPersistentInHierarchy() == persistent) {
            j["gameObjects"].push_back(go->Serialize());
        }
    }
    return j;
}

// Replaces every object, persistent ones included
void Scene::Deserialize(const nlohmann::json& j) {
    Clear();
    CreateObjects(j);
    Flush(); // Crucial: move them from pending to active!
}

// Adds serialized objects as persistent objects, before the existing ones
void Scene::DeserializePersistent(const nlohmann::json& j) {
#ifndef STANDALONE_MODE
    // The commands remember positions in the scene, which are about to change
    CommandHistory::Clear();
#endif

    for (GameObject* go : CreateObjects(j)) {
        go->isPersistent = true;
    }
    Flush();
}

// Creates the objects of a serialized scene and links them to their parents
std::vector<GameObject*> Scene::CreateObjects(const nlohmann::json& j) {
    std::vector<GameObject*> created;
    if (!j.contains("gameObjects")) return created;

    std::unordered_map<uint64_t, GameObject*> objectsById;

    for (const auto& goJson : j["gameObjects"]) {
        GameObject* go = CreateGameObject(goJson.value("name", "Entity"));
        go->Deserialize(goJson);

        created.push_back(go);
        objectsById.emplace(go->id, go);
    }

    // Now that all objects exist in memory, we can safely link children to parents.
    // A parent is always in the same file: two files may contain the same IDs.
    for (GameObject* go : created) {
        if (go->pendingParentId == 0) continue;

        auto it = objectsById.find(go->pendingParentId);
        if (it != objectsById.end()) {
            go->SetParent(it->second);
        } else {
            std::cerr << "[Scene] Warning: Parent ID " << go->pendingParentId
                      << " not found for child " << go->name << std::endl;
        }
    }

    return created;
}

// Instantiates a new GameObject (or a full hierarchy) from a JSON prefab file
GameObject* Scene::Instantiate(const std::string& prefabPath) {
    nlohmann::json j;
    bool loadSuccess = false;

    // Check if we are running in packed (VFS) mode
    if (AssetRegistry::IsPacked()) {
        std::vector<unsigned char> fileData = AssetRegistry::GetFileData(prefabPath);
        
        if (!fileData.empty()) {
            try {
                j = nlohmann::json::parse(fileData.begin(), fileData.end());
                loadSuccess = true;
            } catch (const nlohmann::json::parse_error& e) {
                std::cerr << "[Scene] Prefab JSON parsing error in VFS " << prefabPath << ":\n" << e.what() << std::endl;
            }
        } else {
            std::cerr << "[Scene] Error: Could not open prefab file from VFS: " << prefabPath << std::endl;
            return nullptr; // Fail early
        }
    } 
    else {
        // Standard Editor Mode: Load directly from disk
        std::ifstream file(prefabPath);
        if (!file.is_open()) {
            std::cerr << "[Scene] Error: Could not open prefab file: " << prefabPath << std::endl;
            return nullptr; // Fail early
        }
        
        try {
            file >> j;
            loadSuccess = true;
        } catch (const nlohmann::json::parse_error& e) {
            std::cerr << "[Scene] Prefab JSON parsing error in " << prefabPath << ":\n" << e.what() << std::endl;
        }
        file.close();
    }

    // Safety check before trying to instantiate objects
    if (!loadSuccess) {
        return nullptr;
    }

    if (!j.contains("gameObjects") || !j["gameObjects"].is_array()) {
        std::cerr << "[Scene] Invalid prefab format (missing 'gameObjects' array): " << prefabPath << std::endl;
        return nullptr;
    }
    
    // We need to keep track of Old IDs vs New IDs to rebuild the parent-child links
    std::unordered_map<uint64_t, uint64_t> idMapping;
    std::vector<GameObject*> instantiatedObjects;
    GameObject* rootObject = nullptr;

    // PASS 1: Create all objects and map their IDs
    for (const auto& goJson : j["gameObjects"]) {
        std::string name = goJson.value("name", "Prefab Object");
        
        // Identify the root object (the one with no parent in the prefab)
        bool isRoot = (goJson.value("parentId", 0ULL) == 0);
        if (isRoot) {
            name += " (Clone)";
        }

        GameObject* newObj = CreateGameObject(name);
        
        // Deserialize loads the components AND overwrites the ID with the old one from the JSON
        newObj->Deserialize(goJson); 
        
        uint64_t oldId = newObj->id;
        
        // Generate a fresh unique ID for this specific clone
        newObj->RegenerateID(); 
        uint64_t newId = newObj->id;
        
        // Save the mapping
        idMapping[oldId] = newId;
        instantiatedObjects.push_back(newObj);

        if (isRoot) {
            rootObject = newObj;
            newObj->pendingParentId = 0; // Force the root to spawn at the top level of the Scene
        }
    }

    // Pass 2: Re-link parents using the new generated IDs
    for (GameObject* obj : instantiatedObjects) {
        if (obj != rootObject && obj->pendingParentId != 0) {
            // If the parent was part of this prefab, update its pending ID to the newly cloned parent
            if (idMapping.find(obj->pendingParentId) != idMapping.end()) {
                uint64_t newParentId = idMapping[obj->pendingParentId];
                obj->pendingParentId = newParentId;

                for (GameObject* potentialParent : instantiatedObjects) {
                    if (potentialParent->id == newParentId) {
                        obj->SetParent(potentialParent);
                        break;
                    }
                }
            }
            else {
                // Edge case: If the parent wasn't found in the prefab, try finding it in the scene
                for (const auto& potentialParent : m_gameObjects) {
                    if (potentialParent->id == obj->pendingParentId) {
                        obj->SetParent(potentialParent.get());
                        break;
                    }
                }
            }
        }
    }

    std::cout << "[Scene] Successfully instantiated hierarchy prefab: " << prefabPath << std::endl;
    
    // Return the absolute root of the prefab
    return rootObject;
}

// Returns the top-most GameObject at the given world position, or nullptr if empty
GameObject* Scene::PickObject(Vector2 worldPos, bool includePersistent) {
    // Gather the active objects: we cannot click on invisible ones
    std::vector<SortEntry> pickList = CollectActiveObjects(m_gameObjects, includePersistent);

    // Sort the list by Z-Index (Descending: Highest Z is checked first!)
    std::stable_sort(pickList.begin(), pickList.end(), [](const SortEntry& a, const SortEntry& b) {
        return a.zIndex > b.zIndex; // Note the > sign for descending order
    });

    // Check for collisions in sorted order
    for (const SortEntry& entry : pickList) {
        GameObject* go = entry.object;
        auto transform = go->GetComponent<Transform2d>();
        if (!transform) continue;

        auto position = transform->GetGlobalPosition();

        // Default bounding box
        Rectangle bounds = { position.x - 25.0f, position.y - 25.0f, 50.0f, 50.0f };

        // Try to get precise bounds from a SpriteRenderer
        auto sprite = go->GetComponent<SpriteRenderer>();
        if (sprite && sprite->GetTexture().id != 0) {
            float width = sprite->GetTexture().width * transform->scale.x;
            float height = sprite->GetTexture().height * transform->scale.y;
            bounds = { position.x - (width / 2.0f), position.y - (height / 2.0f), width, height };
        }

        // Try to get precise bounds from a SpriteSheetRenderer
        auto spriteSheet = go->GetComponent<SpriteSheetRenderer>();
        if (spriteSheet && spriteSheet->GetTexture().id != 0) {
            Rectangle sourceRec = spriteSheet->GetSourceRec();
            float width = sourceRec.width * std::abs(transform->scale.x);
            float height = sourceRec.height * std::abs(transform->scale.y);
            bounds = { position.x - (width / 2.0f), position.y - (height / 2.0f), width, height };
        }

        auto shape = go->GetComponent<ShapeRenderer>();
        if (shape) {
            float width = shape->width * std::abs(transform->scale.x);
            float height = shape->height * std::abs(transform->scale.y);
            bounds = { position.x - (width / 2.0f), position.y - (height / 2.0f), width, height };
        }

        // If the click is inside the bounds, return this object immediately
        if (CheckCollisionPointRec(worldPos, bounds)) {
            return go;
        }
    }

    return nullptr;
}

// Checks if the object belongs to this scene, pending objects included
bool Scene::Contains(const GameObject* target) const {
    if (!target) return false;

    auto isTarget = [target](const std::unique_ptr<GameObject>& go) { return go.get() == target; };

    return std::any_of(m_gameObjects.begin(), m_gameObjects.end(), isTarget)
        || std::any_of(m_pendingObjects.begin(), m_pendingObjects.end(), isTarget);
}

// Removes the object and all its descendants from the scene without destroying them
ExtractedHierarchy Scene::ExtractHierarchy(GameObject* target) {
    // In Edit mode, an object created during this frame may still be in the waiting room
    if (!m_isRunning) Flush();

    ExtractedHierarchy hierarchy;

    // The target is only compared here, so it may point to a destroyed object
    bool isInScene = std::any_of(m_gameObjects.begin(), m_gameObjects.end(),
        [target](const std::unique_ptr<GameObject>& go) { return go.get() == target; });
    if (!isInScene) return hierarchy;

    hierarchy.root = target;
    hierarchy.parent = target->GetParent();
    hierarchy.childIndex = target->GetChildIndex();

    // Take the ownership of the target and its descendants
    for (size_t i = 0; i < m_gameObjects.size(); ++i) {
        if (m_gameObjects[i]->IsInHierarchyOf(target)) {
            hierarchy.entries.push_back({ std::move(m_gameObjects[i]), i });
        }
    }

    // Remove the empty pointers from the vector
    std::erase(m_gameObjects, nullptr);

    // The remaining parent must not list the target anymore. Links inside the hierarchy are kept.
    target->SetParent(nullptr);

    return hierarchy;
}

// Puts extracted objects back at their positions, under the same parent
void Scene::InjectHierarchy(ExtractedHierarchy hierarchy) {
    if (hierarchy.entries.empty()) return;

    // In ascending order, each position is valid again once the previous objects are back
    for (ExtractedHierarchy::Entry& entry : hierarchy.entries) {
        size_t index = std::min(entry.sceneIndex, m_gameObjects.size());
        m_gameObjects.insert(m_gameObjects.begin() + index, std::move(entry.object));
    }

    hierarchy.root->SetParentAt(hierarchy.parent, hierarchy.childIndex);
}

// Puts extracted objects at the end of the persistent objects, or of the current scene
void Scene::AppendHierarchy(ExtractedHierarchy hierarchy, GameObject* newParent, bool persistent) {
    if (hierarchy.entries.empty()) return;

    std::unordered_set<uint64_t> usedIds;
    for (const auto& go : m_gameObjects) {
        if (go->IsPersistentInHierarchy() == persistent) usedIds.insert(go->id);
    }

    size_t index = persistent ? GetPersistentEnd() : m_gameObjects.size();
    for (ExtractedHierarchy::Entry& entry : hierarchy.entries) {
        if (usedIds.contains(entry.object->id)) entry.object->RegenerateID();

        entry.object->isPersistent = persistent;
        m_gameObjects.insert(m_gameObjects.begin() + index, std::move(entry.object));
        ++index;
    }

    hierarchy.root->SetParent(newParent);
}

// Position after the last persistent object
size_t Scene::GetPersistentEnd() const {
    auto it = std::find_if(m_gameObjects.begin(), m_gameObjects.end(),
        [](const std::unique_ptr<GameObject>& go) { return !go->isPersistent; });
    return static_cast<size_t>(it - m_gameObjects.begin());
}

// Finds the primary Camera2d in the scene and returns its Raylib equivalent
Camera2D Scene::GetMainCamera(float screenWidth, float screenHeight) const {
    for (const auto& go : m_gameObjects) {
        auto cam = go->GetComponent<Camera2d>();
        if (cam && cam->isMain) {
            return cam->GetCamera(screenWidth, screenHeight);
        }
    }

    // Fallback: If no camera exists in the scene, return a static default camera
    // so the game doesn't crash or render as a black screen.
    Camera2D defaultCam = { 0 };
    defaultCam.zoom = 1.0f;
    defaultCam.offset.x = screenWidth / 2.0f;
    defaultCam.offset.y = screenHeight / 2.0f;
    return defaultCam;
}

// Retrieves the background color defined by the main camera
Color Scene::GetMainCameraBackgroundColor() const {
    for (const auto& go : m_gameObjects) {
        auto cam = go->GetComponent<Camera2d>();
        if (cam && cam->isMain) {
            return cam->backgroundColor;
        }
    }
    // Fallback color if no main camera is found in the scene
    return RAYWHITE; 
}

// Searches for a GameObject by its exact name across the entire scene
GameObject* Scene::FindObjectByName(const std::string& name) {
    // Iterate through the list of GameObjects in the scene
    for (const auto& go : m_gameObjects) {
        if (go && go->name == name) {
            return go.get();
        }
    }

    return nullptr;
}

// Searches for all active GameObjects matching the given tag
std::vector<GameObject*> Scene::FindObjectsWithTag(const std::string& targetTag) {
    std::vector<GameObject*> results;

    // Reserve a small capacity to avoid immediate reallocations
    results.reserve(10);

    for (const auto& go : m_gameObjects) {
        // We only return objects that exist, are active, and have the correct tag
        if (go && go->IsActiveInHierarchy() && go->tag == targetTag) {
            results.push_back(go.get());
        }
    }

    return results;
}

// Recursive function to draw the HUD hierarchy
void Scene::RenderHUDHierarchical(GameObject* node) {
    // Safety check during recursion
    // If we reach a child that is explicitly disabled, we stop rendering it AND its descendants
    if (!node->isActive) return;

    bool isMasking = false;
    
    // 1. Check if this node is a Mask
    Mask* mask = node->GetComponent<Mask>();
    if (mask && mask->isActive) {
        // We need the RectTransform to know WHERE to cut
        if (RectTransform* rt = node->GetComponent<RectTransform>()) {
            Rectangle rect = rt->GetScreenRect();
            
            // Raylib requires integers for Scissor Mode
            BeginScissorMode((int)rect.x, (int)rect.y, (int)rect.width, (int)rect.height);
            isMasking = true;
        }
    }

    // 2. Render this specific node
    node->RenderHUD();

    // 3. Render all children recursively (Painter's Algorithm: children are drawn on top)
    for (GameObject* child : node->GetChildren()) {
        RenderHUDHierarchical(child);
    }

    // 4. Close the mask if we opened one, so it doesn't affect siblings
    if (isMasking) {
        EndScissorMode();
    }
}
