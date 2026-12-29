#pragma once

#include <string>
#include <nlohmann/json.hpp>
#include "scene/Scene.hpp"

// Creates, opens and saves the edited scene, and remembers what was last saved.
class SceneDocument {
    public:
        // Compares a serialized scene with the last saved state.
        // The undo history is not enough: it is limited, and some edits do not go through it.
        bool IsModified(const nlohmann::json& sceneState) const { return sceneState != m_savedState; }

        // The functions below only change currentPath if they succeed

        // Replaces the scene with an empty one, without a file
        void New(Scene& scene, std::string& currentPath);

        // The scene is left untouched if the file cannot be read
        bool Open(Scene& scene, std::string& currentPath, const std::string& filepath);

        // Writes the scene to filepath, which becomes its file
        bool Save(const Scene& scene, std::string& currentPath, const std::string& filepath);

    private:
        // The scene as it was after the last New, Open or Save.
        // It is not read from the file, which may use an older format or omit default values.
        nlohmann::json m_savedState = { { "gameObjects", nlohmann::json::array() } };
};

// Text field to name a scene saved for the first time. Warns if the file already exists.
class SceneNameField {
    public:
        void Draw();

        bool IsEmpty() const { return m_name[0] == '\0'; }

        // Checks if a scene already has this name
        bool FileExists() const;

        std::string GetPath() const;

    private:
        char m_name[128] = "NewScene";
};
