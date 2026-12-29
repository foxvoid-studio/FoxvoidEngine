#pragma once

#include <vector>
#include <memory>
#include <string>
#include <raylib.h>
#include <nlohmann/json.hpp>

// Forward declaration is enough here, or direct include since they are deeply linked
#include "GameObject.hpp"

// A GameObject removed from its Scene with all its descendants, and what is needed to put them back.
struct ExtractedHierarchy {
    struct Entry {
        std::unique_ptr<GameObject> object;
        size_t sceneIndex; // Position in the scene before the extraction
    };

    // Sorted by position in the scene. Empty if nothing was extracted.
    std::vector<Entry> entries;

    GameObject* root = nullptr;

    // Where the root was attached. The parent stays in the scene.
    GameObject* parent = nullptr;
    size_t childIndex = 0;
};

// Owns every GameObject. Updates, sorts, renders and serializes them, and instantiates prefabs.
class Scene {
    public:
        // Factory method to create a new GameObject inside this scene
        GameObject* CreateGameObject(const std::string& name);

        // Read-only access to the game objects for the Editor
        // Returns a constant reference to the vector, preventing external modifications
        const std::vector<std::unique_ptr<GameObject>>& GetGameObjects() const {
            return m_gameObjects;
        }

        // Starts the objects that have not started yet, including the ones created meanwhile
        void Start();

        // Runs one frame of game logic: Update, then the physics steps that are due, then LateUpdate
        void Update(float deltaTime);

        // Memory management separated from game logic
        // Safely adds pending objects and removes destroyed ones
        void Flush();

        // Triggers the render loop for all GameObjects in the scene based on Z-Index.
        // The editor can hide the persistent objects.
        void Render(bool showPersistent = true);

        void RenderHUD(bool showPersistent = true);

        // Destroys every object, persistent ones included
        void Clear();

        // Destroys every object except the persistent ones
        void ClearCurrentScene();

        // Both functions write a JSON file on the disk, and return false on failure

        // Saves the objects of the current scene, without the persistent ones
        bool SaveToFile(const std::string& filepath) const;

        // Saves the persistent objects only
        bool SavePersistentToFile(const std::string& filepath) const;

        // The three functions below support both Editor and Standalone VFS modes.
        // They return false, and leave the scene untouched, if the file cannot be read.

        // Replaces every object, persistent ones included, with the content of a scene file
        bool LoadFromFile(const std::string& filepath);

        // Replaces every object except the persistent ones. Used when the game changes scene.
        // Start() must be called afterwards.
        bool ChangeScene(const std::string& filepath);

        // Adds the objects of a scene file as persistent objects, before the existing ones
        bool AddPersistentObjects(const std::string& filepath);

        // Serializes the objects of the current scene, without the persistent ones
        nlohmann::json Serialize() const;

        // Serializes the persistent objects only
        nlohmann::json SerializePersistent() const;

        // Replaces every object, persistent ones included
        void Deserialize(const nlohmann::json& j);

        // Adds serialized objects as persistent objects, before the existing ones
        void DeserializePersistent(const nlohmann::json& j);

        // Instantiates a new GameObject (or a full hierarchy) from a JSON prefab file
        GameObject* Instantiate(const std::string& prefabPath);

        // Returns the top-most GameObject at the given world position, or nullptr if empty
        GameObject* PickObject(Vector2 worldPos, bool includePersistent = true);

        // Checks if the object belongs to this scene, pending objects included.
        // The pointer is only compared, so it may point to a destroyed object.
        bool Contains(const GameObject* target) const;

        // Removes the object and all its descendants from the scene without destroying them.
        // The result is empty if the object does not belong to the scene.
        ExtractedHierarchy ExtractHierarchy(GameObject* target);

        // Puts extracted objects back at their positions, under the same parent.
        // This parent must be in the scene.
        void InjectHierarchy(ExtractedHierarchy hierarchy);

        // Puts extracted objects at the end of the persistent objects, or of the current scene.
        // An ID already used there is replaced: two scene files may contain the same IDs.
        void AppendHierarchy(ExtractedHierarchy hierarchy, GameObject* newParent, bool persistent);

        // Finds the primary Camera2d in the scene and returns its Raylib equivalent
        Camera2D GetMainCamera(float screenWidth, float screenHeight) const;

        // Retrieves the background color defined by the main camera
        Color GetMainCameraBackgroundColor() const;

        // Searches for a GameObject by its exact name across the entire scene
        GameObject* FindObjectByName(const std::string& name);

        // Searches for all active GameObjects matching the given tag
        std::vector<GameObject*> FindObjectsWithTag(const std::string& targetTag);

    private:
        bool m_isRunning = false;

        // Creates the objects of a serialized scene and links them to their parents.
        // They stay in the waiting room until the next Flush.
        std::vector<GameObject*> CreateObjects(const nlohmann::json& j);

        // Runs FixedUpdate on every object, then one physics step
        void FixedUpdate(float fixedDeltaTime);

        // Drops the simulation time that is waiting for a physics step
        void ResetFixedTime();

        // Time elapsed but not simulated yet, in seconds (always less than one physics step after Update)
        float m_fixedAccumulator = 0.0f;

        // Where the displayed frame stands between the last two physics steps (0 = previous, 1 = last)
        float m_interpolationAlpha = 1.0f;

        // Recursive function to draw the HUD hierarchy
        void RenderHUDHierarchical(GameObject* node);

        // Serializes the objects that are persistent, or the ones that are not
        nlohmann::json SerializeObjects(bool persistent) const;

        // Position after the last persistent object
        size_t GetPersistentEnd() const;

        // The scene owns the GameObjects. The persistent ones come first:
        // they start and update before the others.
        std::vector<std::unique_ptr<GameObject>> m_gameObjects;

        // The waiting room for newly instantiated objects
        std::vector<std::unique_ptr<GameObject>> m_pendingObjects;
};
