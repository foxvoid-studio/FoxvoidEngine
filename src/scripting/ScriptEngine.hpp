#pragma once

#include <string>
#include <filesystem>
#include <map>
// Essential pybind11 headers for embedding the Python interpreter
#include <pybind11/pybind11.h>
#include <pybind11/embed.h>

namespace py = pybind11;

// Starts and stops the embedded Python interpreter, reloads the modified scripts, and counts script errors.
class ScriptEngine {
public:
    // Initializes the Python interpreter
    static void Initialize();

    // Safely shuts down the Python interpreter
    static void Shutdown();

    // Appends a directory to Python's sys.path
    static void AddScriptPath(const std::filesystem::path& path);

    // Imports a Python module (equivalent to a .py file)
    static void LoadModule(const std::string& moduleName);

    // Logs a script error and counts it.
    // Frame-limited runs (--frames N) fail when this count is not zero.
    static void ReportError(const std::string& message, const std::exception& e);

    // Number of script errors reported since startup
    static int GetErrorCount();

#ifndef STANDALONE_MODE
    // Sets the folder whose scripts are hot-reloaded. Call it before importing any of them.
    static void WatchScripts(const std::filesystem::path& directory);

    // Reloads the project scripts if one of their files changed.
    // The files are only checked twice per second, unless force is true.
    static void ReloadChangedScripts(bool force = false);

    // Gives the class of 'fresh' to a living object, which keeps its variables.
    // The variables that only 'fresh' has are added.
    static void UpdateInstance(const py::object& instance, const py::object& fresh);
#endif

private:
#ifndef STANDALONE_MODE
    using FileTimes = std::map<std::string, std::filesystem::file_time_type>;

    // Returns the modification time of every .py file of the watched folder
    static FileTimes ScanScripts();

    // Checks if a Python module comes from the watched folder
    static bool IsProjectModule(const py::object& module);

    // Imports again every loaded module of the project.
    // If one of them fails, puts all the old ones back and returns false.
    static bool ReimportModules();

    static std::filesystem::path s_scriptsPath;
    static FileTimes s_scriptTimes;
#endif
    // Pointer to keep the interpreter alive for the duration of the game
    static py::scoped_interpreter* s_interpreter;

    static int s_errorCount;
};
