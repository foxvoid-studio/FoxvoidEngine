#pragma once

#include <string>
#include <filesystem>
// Essential pybind11 headers for embedding the Python interpreter
#include <pybind11/pybind11.h>
#include <pybind11/embed.h>

namespace py = pybind11;

// Starts and stops the embedded Python interpreter, and counts script errors.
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

private:
    // Pointer to keep the interpreter alive for the duration of the game
    static py::scoped_interpreter* s_interpreter;

    static int s_errorCount;
};
