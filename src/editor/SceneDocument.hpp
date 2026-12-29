#pragma once

#include <string>
#include <nlohmann/json.hpp>
#include "scene/Scene.hpp"

// Creates, opens and saves the open scene, and remembers what was last saved.
// The persistent objects are never affected: see PersistentSceneDocument.
class SceneDocument {
    public:
        // Compares a serialized scene with the last saved state.
        // The undo history is not enough: it is limited, and some edits do not go through it.
        bool IsModified(const nlohmann::json& sceneState) const { return sceneState != m_savedState; }

        const nlohmann::json& GetSavedState() const { return m_savedState; }

        // The functions below only change currentPath if they succeed

        // Replaces the scene with an empty one, without a file
        void New(Scene& scene, std::string& currentPath);

        // The scene is left untouched if the file cannot be read
        bool Open(Scene& scene, std::string& currentPath, const std::string& filepath);

        // Writes the scene to filepath, which becomes its file.
        // Refuses to replace the file of the persistent scene.
        bool Save(const Scene& scene, std::string& currentPath, const std::string& filepath);

    private:
        // The scene as it was after the last New, Open or Save.
        // It is not read from the file, which may use an older format or omit default values.
        nlohmann::json m_savedState = { { "gameObjects", nlohmann::json::array() } };
};

// Loads and saves the persistent objects, which stay in the active scene as long as the project is open.
class PersistentSceneDocument {
    public:
        // Adds the persistent objects to the scene. Called when the project opens,
        // then again to retry if the document is locked.
        void Load(Scene& scene);

        // True if the file exists but cannot be read. Nothing can be added or saved:
        // it would replace the content of the file.
        bool IsLocked() const { return m_isLocked; }

        // Compares the serialized persistent objects with the last saved state
        bool IsModified(const nlohmann::json& persistentState) const { return !m_isLocked && persistentState != m_savedState; }

        // Creates the file and declares it in project.json if the project has no persistent scene yet
        bool Save(const Scene& scene);

        // Checks if an object moved between the two scenes and the persistent scene was not saved since.
        // Closing the open scene could then lose or duplicate this object.
        bool HasExchangedObjects(const nlohmann::json& persistentState, const nlohmann::json& sceneState, const nlohmann::json& savedSceneState) const;

        // Name of the file, empty if there is none yet
        std::string GetFilename() const;

    private:
        bool m_isLocked = false;

        // The persistent objects as they were after the last Load or Save
        nlohmann::json m_savedState = { { "gameObjects", nlohmann::json::array() } };
};

// Text field to name a scene saved for the first time. Warns if the file already exists.
class SceneNameField {
    public:
        void Draw();

        // False if the name is empty, or used by the persistent scene
        bool IsValid() const;

        // Checks if a scene already has this name
        bool FileExists() const;

        std::string GetPath() const;

    private:
        bool IsEmpty() const { return m_name[0] == '\0'; }

        char m_name[128] = "NewScene";
};
