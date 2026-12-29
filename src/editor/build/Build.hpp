#pragma once

#include <string>
#include <vector>
#include <filesystem>
#include <mutex>
#include <atomic>
#include <thread>

#include "IBuilder.hpp"

// Define the available target operating systems for the build process
enum class TargetOS {
    Linux,
    Windows,
    Android,
    Web
};

// Runs an export in a background thread, with its progress and logs.
class Build {
    public:
        // Spawns the background thread and starts the build process
        static void Start(const std::string& outputDir, const std::filesystem::path& projectRoot, const std::string& engineRoot, TargetOS target, ScreenOrientation orientation = ScreenOrientation::Landscape);

        // Asks the running export to stop, without waiting for it
        static void Cancel();

        // Interrupts the running export and waits for its thread.
        // Must be called before the program exits.
        static void Shutdown();

        // Thread-safe accessors for the Editor UI
        static bool IsBuilding();
        // Stays true after the export has stopped, until the next one starts
        static bool IsCancelRequested();
        static int GetProgress();
        static std::string GetStatusMessage();
        static std::vector<std::string> GetLogs();

        // Returns the exit code of the command, or -1 if it could not run or was interrupted
        static int ExecuteCommandWithOutput(const std::string& cmd, int baseProgress, int maxProgress);
        static void LogMessage(const std::string& msg);
        static void LogWarning(const std::string& msg);
        static void LogError(const std::string& msg);

    private:
        // Entry point of the thread: runs the export and publishes its result
        static void RunThread(std::string outputDir, std::filesystem::path projectRoot, std::string engineRoot, TargetOS target, ScreenOrientation orientation);

        // Runs every step. Returns false if one of them failed or was interrupted.
        static bool Export(const std::string& outputDir, const std::filesystem::path& projectRoot, const std::string& engineRoot, TargetOS target, ScreenOrientation orientation);

        static void SetStatus(const std::string& status);

        static std::thread s_thread;

        // Thread-safe state
        static std::atomic<bool> s_isBuilding;
        static std::atomic<bool> s_cancelRequested;
        static std::atomic<int> s_buildProgress;
        static std::mutex s_buildMutex;
        static std::string s_buildStatusMsg;
        static std::vector<std::string> s_buildLogs;
};
