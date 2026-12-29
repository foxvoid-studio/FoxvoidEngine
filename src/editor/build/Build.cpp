#include "Build.hpp"

#include "core/utils/ProjectSettings.hpp"
#include "core/assets/AssetRegistry.hpp"
#include "core/assets/PakWriter.hpp"

#include "ChildProcess.hpp"

// Include our specific builders
#include "IBuilder.hpp"
#include "WindowsBuilder.hpp"
#include "LinuxBuilder.hpp"
#include "AndroidBuilder.hpp"
#include "WebBuilder.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <memory>

// Initialize static members
std::thread Build::s_thread;
std::atomic<bool> Build::s_isBuilding{false};
std::atomic<bool> Build::s_cancelRequested{false};
std::atomic<int> Build::s_buildProgress{0};
std::mutex Build::s_buildMutex;
std::string Build::s_buildStatusMsg = "";
std::vector<std::string> Build::s_buildLogs;

void Build::Start(const std::string& outputDir, const std::filesystem::path& projectRoot, const std::string& engineRoot, TargetOS target, ScreenOrientation orientation) {
    if (s_isBuilding) return; // Prevent multiple builds at the same time

    // The previous export is over, but its thread still has to be joined
    if (s_thread.joinable()) s_thread.join();

    s_isBuilding = true;
    s_cancelRequested = false;
    s_buildProgress = 0;

    {
        std::lock_guard<std::mutex> lock(s_buildMutex);
        s_buildStatusMsg = "Initializing Build...";
        s_buildLogs.clear();
    }

    s_thread = std::thread(&Build::RunThread, outputDir, projectRoot, engineRoot, target, orientation);
}

void Build::Cancel() {
    if (s_isBuilding) s_cancelRequested = true;
}

void Build::Shutdown() {
    if (s_isBuilding) {
        std::cout << "[Build] The editor is closing: export interrupted, the output folder is incomplete." << std::endl;
        s_cancelRequested = true;
    }
    if (s_thread.joinable()) s_thread.join();
}

bool Build::IsBuilding() {
    return s_isBuilding.load();
}

bool Build::IsCancelRequested() {
    return s_cancelRequested.load();
}

int Build::GetProgress() {
    return s_buildProgress.load();
}

std::string Build::GetStatusMessage() {
    std::lock_guard<std::mutex> lock(s_buildMutex);
    return s_buildStatusMsg;
}

std::vector<std::string> Build::GetLogs() {
    std::lock_guard<std::mutex> lock(s_buildMutex);
    return s_buildLogs; // Returns a safe copy for the UI to iterate over
}

void Build::SetStatus(const std::string& status) {
    std::lock_guard<std::mutex> lock(s_buildMutex);
    s_buildStatusMsg = status;
}

void Build::LogMessage(const std::string& msg) {
    std::lock_guard<std::mutex> lock(s_buildMutex);
    s_buildLogs.push_back(msg);
}

void Build::LogWarning(const std::string& msg) {
    LogMessage("[Warning] " + msg);
}

void Build::LogError(const std::string& msg) {
    LogMessage("[Error] " + msg);
}

void Build::RunThread(std::string outputDir, std::filesystem::path projectRoot, std::string engineRoot, TargetOS target, ScreenOrientation orientation) {
    bool success = false;

    // An exception leaving the thread would terminate the whole editor
    try {
        success = Export(outputDir, projectRoot, engineRoot, target, orientation);
    } catch (const std::exception& e) {
        LogError(std::string("Unexpected error: ") + e.what());
        SetStatus("FAILED: unexpected error.");
    }

    if (success) {
        LogMessage("--- BUILD FINISHED SUCCESSFULLY ---");
        SetStatus("SUCCESS! Game exported to: " + outputDir);
    } else if (s_cancelRequested) {
        LogWarning("Export cancelled.");
        SetStatus("Export cancelled. The output folder is incomplete.");
    }

    s_buildProgress = success ? 100 : -1;
    s_isBuilding = false;
}

bool Build::Export(const std::string& outputDir, const std::filesystem::path& projectRoot, const std::string& engineRoot, TargetOS target, ScreenOrientation orientation) {
    std::filesystem::path buildDir = projectRoot / outputDir;

    // --- STRATEGY PATTERN IN ACTION ---
    // Instantiate the correct builder based on the target OS requested
    std::unique_ptr<IBuilder> builder;
    if (target == TargetOS::Windows) {
        builder = std::make_unique<WindowsBuilder>();
    } else if (target == TargetOS::Android) {
        builder = std::make_unique<AndroidBuilder>();
    } else if (target == TargetOS::Web) {
        builder = std::make_unique<WebBuilder>();
    } else {
        builder = std::make_unique<LinuxBuilder>();
    }

    // Step 1: Configuration (OS Specific, handled by the builder)
    SetStatus("Step 1/3: Configuring CMake...");
    if (!builder->Configure(buildDir.string(), engineRoot)) {
        SetStatus("FAILED during CMake configuration.");
        return false;
    }
    if (s_cancelRequested) return false;

    // Step 2: Packing Assets (Universal Step - OS Independent)
    // NOTE: Must happen BEFORE compilation because Emscripten needs data.pak during the linking phase!
    SetStatus("Step 2/3: Packing Assets into data.pak...");
    s_buildProgress = 20;

    // The packer (Virtual File System)
    // UUIDs come from the editor's registry, which creates missing .meta files on the fly
    PakWriter::Result pak = PakWriter::Write(projectRoot, buildDir / "data.pak",
        [](const std::filesystem::path& path) { return (uint64_t)AssetRegistry::GetUUIDForPath(path); });

    if (!pak.success) {
        LogError("Packing failed: " + pak.error);
        SetStatus("FAILED while packing assets.");
        return false;
    }
    LogMessage("Packed " + std::to_string(pak.fileCount) + " files into data.pak");
    if (s_cancelRequested) return false;

    // Step 3: Compilation (OS Specific, handled by the builder)
    SetStatus("Step 3/3: Compiling Game (This will take a moment)...");
    s_buildProgress = 40;

    if (!builder->Compile(buildDir.string())) {
        SetStatus("FAILED during compilation.");
        return false;
    }
    if (s_cancelRequested) return false;

    s_buildProgress = 95;

    // For Web, the builder renames the HTML/JS/WASM files itself in CopyDependencies.
    // For Android and Desktop, we handle the primary binary renaming here.
    std::filesystem::path originalExe;
    if (target != TargetOS::Web) {
        // Rename the executable based on the Project Name
        std::string safeProjectName = ProjectSettings::GetProjectName();
        std::replace(safeProjectName.begin(), safeProjectName.end(), ' ', '_');

        // Android shared libraries keep their 'lib' prefix (libFoxvoidStandalone.so)
        std::string prefix = (target == TargetOS::Android) ? "lib" : "";
        // Ask the builder for the correct extension (.exe, .so, etc.)
        std::string extension = builder->GetExecutableExtension();

        originalExe = buildDir / (prefix + "FoxvoidStandalone" + extension);

        // Fallback for CMake multi-config generators that create a Release/ folder
        if (!std::filesystem::exists(originalExe)) {
            originalExe = buildDir / "Release" / (prefix + "FoxvoidStandalone" + extension);
        }

        if (std::filesystem::exists(originalExe)) {
            std::filesystem::copy_file(originalExe, buildDir / (prefix + safeProjectName + extension), std::filesystem::copy_options::overwrite_existing);
        } else {
            LogWarning("Could not find the executable to rename. Checked: " + originalExe.string());
        }
    }

    // OS-specific packaging (e.g., the APK). It runs BEFORE removing the original
    // executable, because AndroidBuilder needs the original filename to find it.
    if (!builder->CopyDependencies(buildDir, engineRoot, orientation)) {
        SetStatus("FAILED during packaging.");
        return false;
    }

    if (!originalExe.empty()) {
        std::filesystem::remove(originalExe);
    }
    return true;
}

int Build::ExecuteCommandWithOutput(const std::string& cmd, int baseProgress, int maxProgress) {
    auto onLine = [baseProgress, maxProgress](const std::string& line) {
        LogMessage(line);

        // Look for a percentage such as "[ 42%]" to move the progress bar
        size_t pctPos = line.find('%');
        if (pctPos == std::string::npos) return;

        size_t start = pctPos;
        while (start > 0 && std::isdigit(static_cast<unsigned char>(line[start - 1]))) start--;
        if (start == pctPos) return;

        try {
            int extractedPct = std::clamp(std::stoi(line.substr(start, pctPos - start)), 0, 100);
            s_buildProgress = baseProgress + extractedPct * (maxProgress - baseProgress) / 100;
        } catch (const std::exception&) {
            // Number too large: not a percentage
        }
    };

    int exitCode = ChildProcess::Run(cmd, onLine, s_cancelRequested);
    if (exitCode != 0 && !s_cancelRequested) {
        LogError("Command failed with code " + std::to_string(exitCode) + ": " + cmd);
    }
    return exitCode;
}
