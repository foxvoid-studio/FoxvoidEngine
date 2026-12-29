#pragma once

#include <string>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <raylib.h>

// Reads and writes project.json, and creates new projects.
class ProjectSettings {
    public:
        // Attempts to load an existing project from a project.json file
        // Returns true if successful, false otherwise.
        static bool Load(const std::filesystem::path& projectFilePath);

        // Generates a new project directory structure and a default project.json
        static bool CreateNewProject(const std::filesystem::path& rootDirectory, const std::string& projectName);

        // Getters
        static std::string GetProjectName();
        static int GetWindowWidth();
        static int GetWindowHeight();

        // Physics Settings

        // Accepted ranges, shared with the editor
        static constexpr int MIN_FIXED_RATE = 30;
        static constexpr int MAX_FIXED_RATE = 240;
        static constexpr float MIN_CELL_SIZE = 10.0f;
        static constexpr float MAX_CELL_SIZE = 10000.0f;

        // World gravity, in pixels per second squared (positive Y points down)
        static Vector2 GetGravity();

        // Number of physics steps per second
        static int GetPhysicsFixedRate();

        // Size of the cells of the physics broad phase, in pixels.
        // A good value is a little larger than most of the moving objects.
        static float GetPhysicsCellSize();

        // Changes the values in memory: call Save() to write them to project.json
        static void SetPhysicsSettings(Vector2 gravity, int fixedRate, float cellSize);

        // Build Settings
        static std::string GetStartScenePath();
        static void SetStartScenePath(const std::string& path);

        // Scene whose objects are loaded once and survive every scene change. Empty if there is none.
        static std::string GetPersistentScenePath();

        static void SetPersistentScenePath(const std::string& path);

        // Checks if a path, relative or absolute, is the one of the persistent scene
        static bool IsPersistentScene(const std::filesystem::path& path);

        // Engine Directory Tracking
        static std::filesystem::path GetEngineRoot();
        static void SetEngineRoot(const std::filesystem::path& path);

        // Saves the current JSON configuration back to the project.json file on disk
        static bool Save();

        // Returns the root directory of the currently loaded project
        static std::filesystem::path GetProjectRoot();

        // Helper to get the full path to the asseets folder of the current project
        static std::filesystem::path GetAssetsPath();

    private:
        // Stores the parsed JSON configuration in memory
        static nlohmann::json s_config;

        // Store the absolute path to the project's root folder
        static std::filesystem::path s_projectRoot;

        // Stores the original path where the engine was launched
        static std::filesystem::path s_engineRoot;
};
