#pragma once

#ifndef STANDALONE_MODE
#include <imgui.h>
#endif

#include <nlohmann/json.hpp>
#include "editor/EditorViewMode.hpp"
#include "scene/Scene.hpp"
#include "scene/GameObject.hpp"

// Panel for Play / Stop and Save / Load controls
class ToolbarPanel {
    public:
        void Draw(Scene& activeScene, GameObject*& selectedObject, EditorViewMode& currentViewMode);

        // Ends the Play session and restores the edited scene, persistent objects included
        void Stop(Scene& activeScene, GameObject*& selectedObject, EditorViewMode& currentViewMode);

        // What Stop will restore. Only valid during Play.
        const nlohmann::json& GetSceneBackup() const { return m_sceneBackup; }
        const nlohmann::json& GetPersistentBackup() const { return m_persistentBackup; }

        // Path of the edited scene during Play. Scripts can load another scene meanwhile.
        const std::string& GetScenePathBeforePlay() const { return m_savedScenePathBeforePlay; }

    private:
        // Stores the original scene path to restore it when STOP is pressed
        std::string m_savedScenePathBeforePlay = "";

        nlohmann::json m_sceneBackup;
        nlohmann::json m_persistentBackup;
};
