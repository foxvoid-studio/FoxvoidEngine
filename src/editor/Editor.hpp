#pragma once

#include <cstdint>
#include <string>
#include <filesystem>
#include <memory>
#include <vector>
#include <raylib.h>
#include <pybind11/pybind11.h>

#include "scene/Scene.hpp"
#include "scene/GameObject.hpp"

#include "editor/EditorViewMode.hpp"

// Editor Panels
#include "editor/EditorConsole.hpp"
#include "editor/MainMenuBar.hpp"
#include "editor/SceneDocument.hpp"
#include "editor/UnsavedChangesDialog.hpp"
#include "editor/panels/HierarchyPanel.hpp"
#include "editor/panels/InspectorPanel.hpp"
#include "editor/panels/ProjectPanel.hpp"
#include "editor/panels/SceneViewPanel.hpp"
#include "editor/panels/GameViewPanel.hpp"
#include "editor/panels/ToolbarPanel.hpp"
#include "editor/panels/InputSettingsPanel.hpp"
#include "editor/panels/TilePalettePanel.hpp"
#include "editor/panels/GameStatePanel.hpp"
#include "editor/panels/ProjectHubPanel.hpp"
#include "editor/panels/PerformancePanel.hpp"
#include "editor/panels/CodeEditorPanel.hpp"
#include "editor/panels/PrefabEditorPanel.hpp"

// Owns every panel, the selection and the scene view texture. Drawn by Engine::Render.
class [[gnu::visibility("default")]] Editor {
    public:
        Editor(int windowWidth, int windowHeight);
        ~Editor();

        // The main function that orchestrates all editor rendering
        void Draw(Scene& activeScene, RenderTexture2D& gameTexture, bool& isRunning, std::string& currentScenePath);

        // Called when the user closes the window. The next Draw stops the engine,
        // or first asks what to do with a running export and unsaved changes.
        void RequestQuit() { m_quitRequested = true; }

    private:
        void ApplyModernTheme();

        bool m_isProjectLoaded = false;
        ProjectHubPanel m_projectHub;

        void OnProjectLoaded();

        bool m_quitRequested = false;

        // The edited scene. During Play, the active scene is the running game instead.
        SceneDocument m_sceneDocument;

        // The persistent objects, always loaded in the active scene
        PersistentSceneDocument m_persistentDocument;

        // Set by the button of the Persistent node. Only affects the Scene view.
        bool m_showPersistentObjects = true;

        // Checks if the object is not displayed in the Scene view because of the button above
        bool IsHiddenInSceneView(const GameObject* object) const;

        // Asterisks of the Hierarchy panel. Comparing the scenes is expensive,
        // so it is only done after a user input, and not at every frame.
        bool m_isSceneModified = false;
        bool m_isPersistentModified = false;
        bool m_modifiedMarksOutdated = true;
        double m_lastModifiedCheck = 0.0;
        void UpdateModifiedMarks(const Scene& activeScene);

        UnsavedChangesDialog m_unsavedChangesDialog;

        // Runs what the panels and the window asked for during the frame: save, new scene, open, close, quit.
        // Each of them first goes through the dialog if it would lose unsaved changes.
        void HandleRequests(Scene& activeScene, bool& isRunning, std::string& currentScenePath);
        void HandleOpenRequest(const std::filesystem::path& path, Scene& activeScene, std::string& currentScenePath);

        // Saves the open scene and the persistent scene, if they are modified
        void SaveModifiedScenes(Scene& activeScene, std::string& currentScenePath);

        // The edited scenes, serialized. During Play, these are the backups that Stop will restore.
        nlohmann::json GetSceneState(const Scene& activeScene) const;
        nlohmann::json GetPersistentState(const Scene& activeScene) const;

        // Restores the edited scenes if the game is running
        void StopGame(Scene& activeScene);

        // Each function adds the document to the list if it has unsaved changes
        void AddUnsavedScene(std::vector<UnsavedDocument>& documents, Scene& activeScene, std::string& currentScenePath);
        void AddUnsavedPersistentScene(std::vector<UnsavedDocument>& documents, Scene& activeScene);
        void AddUnsavedPrefab(std::vector<UnsavedDocument>& documents);
        void AddUnsavedScript(std::vector<UnsavedDocument>& documents);

        // Same thing for an action that only closes the open scene. The persistent scene stays open,
        // so it is only added if an object moved from one scene to the other.
        void AddUnsavedBeforeClosingScene(std::vector<UnsavedDocument>& documents, Scene& activeScene, std::string& currentScenePath);

        // Editor State
        GameObject* m_selectedObject = nullptr;

        // ID of the selected object at the end of the last frame, 0 if there was none.
        // It tells the object apart from a new one allocated at the same address.
        uint64_t m_selectedObjectId = 0;

        // Checks if the selected object still exists in the active scene or in the open prefab
        bool IsSelectionAlive(const Scene& activeScene);

        // Deselects the object if it was destroyed, or removed by an undo
        void ValidateSelection(const Scene& activeScene);

        // Track the currently selected ScriptableObject
        pybind11::object m_selectedAsset = pybind11::none();
        
        // Track where it's saved
        std::string m_selectedAssetPath = ""; 

        std::string m_imguiIniPath;

        EditorViewMode m_currentViewMode = EditorViewMode::Scene;

        bool m_showGlobalGrid = true;
        
        // TileMap Painting State
        int m_selectedTileID = -1;
        int m_selectedLayer = 0;
        TileTool m_currentTileTool = TileTool::Brush; // Tracks the active painting tool
        
        std::filesystem::path m_assetsPath = "assets";

        // Editor Specific Rendering
        RenderTexture2D m_sceneTexture; // Only the editor needs to render the scene with gizmos
        std::unique_ptr<EditorCamera> m_editorCamera;

        // Console Redirection
        std::unique_ptr<ConsoleSink> m_coutRedirect;
        std::unique_ptr<ConsoleSink> m_cerrRedirect;

        // Panels
        EditorConsole m_console;
        ToolbarPanel m_toolbarPanel;
        SceneViewPanel m_sceneViewPanel;
        GameViewPanel m_gameViewPanel;
        HierarchyPanel m_hierarchyPanel;
        InspectorPanel m_inspectorPanel;
        ProjectPanel m_projectPanel;
        InputSettingsPanel m_inputSettingsPanel;
        GameStatePanel m_gameStatePanel;
        MainMenuBar m_mainMenuBar;
        TilePalettePanel m_tilePalettePanel;
        PerformancePanel m_performancePanel;
        CodeEditorPanel m_codeEditorPanel;
        PrefabEditorPanel m_prefabPanel;
};
