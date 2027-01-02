#include "ToolbarPanel.hpp"
#include <iostream>
#include "core/GameStateManager.hpp"
#include "core/Engine.hpp"
#include "audio/AudioSource.hpp"
#include "editor/commands/CommandHistory.hpp"
#include "network/HttpClient.hpp"
#include "core/events/EventBus.hpp"
#include "scripting/ScriptEngine.hpp"

void ToolbarPanel::Draw(Scene& activeScene, GameObject*& selectedObject, EditorViewMode& currentViewMode) {
    ImGui::Begin("Toolbar");

    // Change button color and text based on the current state
    if (!Engine::Get()->IsPlaying()) {
        // Green Play Button
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.7f, 0.2f, 1.0f));
        if (ImGui::Button("PLAY")) {
            // Now, so that start() already runs the new code
            ScriptEngine::ReloadChangedScripts(true);
            Engine::Get()->SetPlaying(true);
            // Set the flag to switch to the Game view
            currentViewMode = EditorViewMode::Game;
            
            std::cout << "[Editor] Entered PLAY mode." << std::endl;
            
            selectedObject = nullptr;

            m_savedScenePathBeforePlay = Engine::Get()->GetCurrentScenePath();
            
            // Scripts can destroy the objects that the commands point to. Stop restores the backup,
            // so nothing done during Play needs an undo.
            CommandHistory::SetEnabled(false);

            // Backup both scenes before any scripts modify them
            m_sceneBackup = activeScene.Serialize();
            m_persistentBackup = activeScene.SerializePersistent();

            // Reload the fresh global variables from disk before starting
            GameStateManager::Load();

            // Before the scripts start: they may play the same music
            AudioSource::StopPreview();

            // Start the game logic
            activeScene.Start();
        }
        ImGui::PopStyleColor();
    } else {
        // Red Stop Button
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.2f, 0.2f, 1.0f));
        if (ImGui::Button("STOP")) {
            Stop(activeScene, selectedObject, currentViewMode);
        }
        ImGui::PopStyleColor();
    }
    
    ImGui::End();
}

void ToolbarPanel::Stop(Scene& activeScene, GameObject*& selectedObject, EditorViewMode& currentViewMode) {
    Engine::Get()->SetPlaying(false);
    currentViewMode = EditorViewMode::Scene;

    std::cout << "[Editor] Entered EDIT mode." << std::endl;

    selectedObject = nullptr;

    // A late response must not call a script of the session that just ended
    HttpClient::CancelAll();

    // The scripts of the session unsubscribe when they are destroyed, just below
    EventBus::ClearDetached();

    // Restore both scenes to their initial state
    activeScene.Deserialize(m_sceneBackup);
    activeScene.DeserializePersistent(m_persistentBackup);

    // The objects are safe from the scripts again
    CommandHistory::SetEnabled(true);

    Engine::Get()->SetCurrentScenePath(m_savedScenePathBeforePlay);

    // Restore the global variables so the Editor UI reflects the defaults
    GameStateManager::Load();
}
