#pragma once

#include <raylib.h>
#include <string>
#include <utility>
#include <nlohmann/json.hpp>
#include "scene/Scene.hpp"
#include "scene/GameObject.hpp"
#include "editor/EditorCamera.hpp"
#include "editor/EditorViewMode.hpp"

// Edits a prefab in its own Scene.
class PrefabEditorPanel {
    public:
        PrefabEditorPanel();
        ~PrefabEditorPanel();

        // Main draw loop for the ImGui window
        void Draw(EditorViewMode& currentViewMode);

        // Loads a .prefab file into the isolated scene.
        // Returns false, and keeps the current prefab, if the file cannot be read.
        bool OpenPrefab(const std::string& filepath);

        // Returns false if the file could not be written
        bool SavePrefab();

        void ClosePrefab();

        // Checks if the open prefab has unsaved changes
        bool IsModified() const { return m_isOpen && m_prefabScene.Serialize() != m_savedState; }

        // Returns true once after the user asked to close the panel.
        // The panel does not close itself: the editor may have to ask about unsaved changes first.
        bool TakeCloseRequest() { return std::exchange(m_closeRequested, false); }

        const std::string& GetFilepath() const { return m_currentFilepath; }

        // Returns true if the user is currently editing a prefab
        bool IsOpen() const { return m_isOpen; }

        // Exposes the isolated scene to the HierarchyPanel
        Scene& GetPrefabScene() { return m_prefabScene; }

    private:
        bool m_isOpen;
        bool m_closeRequested = false;
        std::string m_currentFilepath;
        
        // The completely isolated environment!
        Scene m_prefabScene;

        // The prefab as it was after the last open or save
        nlohmann::json m_savedState;

        RenderTexture2D m_renderTexture;
        EditorCamera m_camera;
};
