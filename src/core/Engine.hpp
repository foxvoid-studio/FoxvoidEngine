#pragma once

#include <string>
#include <filesystem>
#include <memory>
#include <raylib.h>

#include "scene/Scene.hpp"

#ifndef STANDALONE_MODE
class Editor;
#endif

// The Engine class encapsulates the core loop and window management.
class Engine {
    public:
        // Constructor initializes the Raylib window and core systems
        Engine(int width, int height, const std::string& title);
        
        // Destructor ensures proper cleanup of Raylib resources
        ~Engine();

        // Deleted copy constructor and assignment operator to prevent 
        // duplicating the engine instance (Singleton-like behavior)
        Engine(const Engine&) = delete;
        Engine& operator=(const Engine&) = delete;

        // Starts the main game loop
        void Run();

        // Executes exactly one frame of the game.
        // Extracted for WebAssembly compatibility.
        void MainLoopStep();

        // Returns the active instance of the Engine
        static Engine* Get() { return s_instance; }
        
        // Returns a reference to the active scene to allow GameObject instantiation
        Scene& GetActiveScene() { return m_activeScene; }

        // Getters for internal game resolution
        int GetTargetWidth() const { return m_windowWidth; }
        int GetTargetHeight() const { return m_windowHeight; }

        // Allows updating the engine's internal resolution at runtime
        void UpdateResolution(int width, int height);

        // Requests a scene change for the start of the next frame
        void LoadScene(const std::string& scenePath);

        // Adds the persistent scene of the project to the active scene, if there is one.
        // Called once when an exported game begins, before Scene::Start. The editor keeps it open instead.
        void LoadPersistentScene();

        void SetPlaying(bool playing);
        bool IsPlaying() const;

        // Stops the main loop after the given number of frames (0 = no limit).
        // Used by the CI smoke test through the --frames command line option.
        void SetMaxFrames(int maxFrames) { m_maxFrames = maxFrames; }

        // Allows the editor to query the currently loaded scene file
        const std::string& GetCurrentScenePath() const { return m_currentScenePath; }

        // Allows the editor to forcefully restore the scene path after a play session
        void SetCurrentScenePath(const std::string& path) { m_currentScenePath = path; }

    private:
        // Core loop stages
        void ProcessInput();
        void Update(float deltaTime);
        void Render();

        // Performs the scene change requested by LoadScene
        void ChangeToPendingScene();

        // Engine state
        bool m_isRunning;

        // Frame limit (0 = unlimited) and number of frames executed so far
        int m_maxFrames = 0;
        int m_frameCount = 0;

        // Play / Edit mode state
        // True when  the game is running, False when in Editor mode
        bool m_isPlaying;

        int m_windowWidth;
        int m_windowHeight;
        std::string m_windowTitle;

        Scene m_activeScene;

        // Render texture
        RenderTexture2D m_gameTexture; // What the Player sees

        std::string m_currentScenePath = "";

        // Stores the path of the scene waiting to be loaded
        std::string m_pendingScenePath = "";

#ifndef STANDALONE_MODE
        std::unique_ptr<Editor> m_editor;
#endif

        // Static pointer holding the unique Engine instance
        static Engine* s_instance;
};
