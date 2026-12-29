#pragma once

#include <string>
#include <filesystem>
#include <utility>
#include "scene/Scene.hpp"
#include "editor/SceneDocument.hpp"
#include "editor/panels/InputSettingsPanel.hpp"
#include "editor/panels/GameStatePanel.hpp"

// Main menu, with the save and build popups.
class MainMenuBar {
    public:
        MainMenuBar() = default;
        ~MainMenuBar() = default;

        // Draws the menu bar and handles the Save as popup.
        // sceneShortcuts is false when the shortcuts belong to another panel.
        void Draw(Scene& activeScene, std::string& currentScenePath, SceneDocument& sceneDocument, bool sceneShortcuts, bool& quitRequested, InputSettingsPanel& inputPanel, GameStatePanel& gameStatePanel, bool& showGlobalGrid);

        // Returns true once after the user chose New Scene.
        // The editor may have to ask about unsaved changes first.
        bool TakeNewSceneRequest() { return std::exchange(m_newSceneRequested, false); }

        // Returns true once after the user asked to save. The editor saves the open scene and the persistent scene.
        bool TakeSaveRequest() { return std::exchange(m_saveRequested, false); }

        // Asks for a name, then saves the open scene
        void OpenSaveAsPopup() { m_openSavePopup = true; }

        // Shows the question in the export window. It is always open while an export runs.
        void AskQuitConfirmation() { m_confirmQuit = true; }

    private:
        bool m_newSceneRequested = false;
        bool m_saveRequested = false;

        bool m_openSavePopup = false;
        SceneNameField m_sceneNameField;

        // The last attempt of the Save as popup failed
        bool m_saveFailed = false;

        // Flag to control the physics settings modal
        bool m_openPhysicsPopup = false;

        // Flag to control the build configuration modal
        bool m_openBuildPopup = false;

        // Multi-threading and progress tracking for the Build system
        bool m_openBuildProgressPopup = false;

        // The user tried to close the editor during an export
        bool m_confirmQuit = false;
};
