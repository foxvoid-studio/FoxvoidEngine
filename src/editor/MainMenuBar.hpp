#pragma once

#include <string>
#include <filesystem>
#include "scene/Scene.hpp"
#include "editor/panels/InputSettingsPanel.hpp"
#include "editor/panels/GameStatePanel.hpp"

// Main menu, with the save and build popups.
class MainMenuBar {
    public:
        MainMenuBar() = default;
        ~MainMenuBar() = default;

        // Draws the menu bar and handles the Save as popup
        void Draw(Scene& activeScene, std::string& currentScenePath, bool& isRunning, GameObject*& selectedObject, InputSettingsPanel& inputPanel, GameStatePanel& gameStatePanel, bool& showGlobalGrid);

        // Shows the question in the export window. It is always open while an export runs.
        void AskQuitConfirmation() { m_confirmQuit = true; }

    private:
        bool m_openSavePopup = false;

        // Flag to control the physics settings modal
        bool m_openPhysicsPopup = false;

        // Flag to control the build configuration modal
        bool m_openBuildPopup = false;

        // Multi-threading and progress tracking for the Build system
        bool m_openBuildProgressPopup = false;

        // The user tried to close the editor during an export
        bool m_confirmQuit = false;
};
