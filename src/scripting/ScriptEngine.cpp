#include "ScriptEngine.hpp"
#include "ScriptBindings.hpp"
#include <iostream>

#ifndef STANDALONE_MODE
#include "DataManager.hpp"
#include "ScriptComponent.hpp"
#include <algorithm>
#include <chrono>
#include <vector>
#endif

PYBIND11_EMBEDDED_MODULE(foxvoid, m) {
    BindCore(m);
    BindInput(m);
    BindMathAndPhysics(m);
    BindGraphics(m);
    BindGUI(m);
    BindAudio(m);
    BindNetwork(m);
}

py::scoped_interpreter* ScriptEngine::s_interpreter = nullptr;
int ScriptEngine::s_errorCount = 0;

#ifndef STANDALONE_MODE
std::filesystem::path ScriptEngine::s_scriptsPath;
ScriptEngine::FileTimes ScriptEngine::s_scriptTimes;
#endif

void ScriptEngine::Initialize() {
    // Prevent double initialization
    if (!s_interpreter) {
        try {
            // 1. Start the Python interpreter
            s_interpreter = new py::scoped_interpreter();
            
            // 2. Import the 'sys' module to configure the path
            py::module_ sys = py::module_::import("sys");
            
            // 3. Append our specific scripts folder to sys.path
            // This allows us to just say "import main" to load "assets/scripts/main.py"
            sys.attr("path").attr("append")("assets/scripts");

#ifdef STANDALONE_MODE
            // VFS FULL C++ LOADER
            // We import our own engine module
            py::module_ foxvoid = py::module_::import("foxvoid");
            
            // Instantiate the C++ VFSFinder
            py::object finder = foxvoid.attr("VFSFinder")();
            
            // Insert it at index 0 of sys.meta_path so it has highest priority
            sys.attr("meta_path").attr("insert")(0, finder);
            
            std::cout << "[ScriptEngine] Full C++ VFS Loader injected into Python." << std::endl;
#endif

            std::cout << "[ScriptEngine] Python (pybind11) Initialized." << std::endl;
        } catch (const py::error_already_set& e) {
            ReportError("[ScriptEngine] Failed to initialize Python", e);
        }
    }
}

void ScriptEngine::Shutdown() {
    if (s_interpreter) {
        // Deleting the scoped_interpreter safely finalizes Python
        delete s_interpreter;
        s_interpreter = nullptr;
        std::cout << "[ScriptEngine] Python Shutdown complete." << std::endl;
    }
}

void ScriptEngine::AddScriptPath(const std::filesystem::path& path) {
    try {
        py::module_ sys = py::module_::import("sys");
        // Append the absolute path as a string to Python's path list
        sys.attr("path").attr("append")(path.string());
        std::cout << "[ScriptEngine] Added to Python path: " << path.string() << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "[ScriptEngine] Failed to add script path: " << e.what() << std::endl;
    }
}

void ScriptEngine::LoadModule(const std::string& moduleName) {
    try {
        // Dynamically import the python module
        py::module_ mod = py::module_::import(moduleName.c_str());
        
        std::cout << "[ScriptEngine] Python module loaded successfully: " << moduleName << std::endl;
    } catch (const py::error_already_set& e) {
        // pybind11 provides excellent error traces directly from Python
        std::cerr << "[ScriptEngine] Python Error while loading module '" << moduleName << "':\n" << e.what() << std::endl;
    }
}

void ScriptEngine::ReportError(const std::string& message, const std::exception& e) {
    s_errorCount++;
    std::cerr << message << ":\n" << e.what() << std::endl;
}

int ScriptEngine::GetErrorCount() {
    return s_errorCount;
}


#ifndef STANDALONE_MODE
void ScriptEngine::WatchScripts(const std::filesystem::path& directory) {
    std::error_code error;
    s_scriptsPath = std::filesystem::weakly_canonical(directory, error);
    s_scriptTimes = ScanScripts();

    // Python compares the size and the time in seconds of a script with its .pyc file:
    // it could miss the second of two quick saves
    py::module_::import("sys").attr("dont_write_bytecode") = true;
}

ScriptEngine::FileTimes ScriptEngine::ScanScripts() {
    FileTimes times;
    std::error_code error;

    std::filesystem::recursive_directory_iterator it(s_scriptsPath, error);
    const std::filesystem::recursive_directory_iterator end;

    while (!error && it != end) {
        if (it->path().extension() == ".py") {
            // The file may disappear at any time: some code editors replace it when they save
            std::error_code timeError;
            const auto time = std::filesystem::last_write_time(it->path(), timeError);
            if (!timeError) times[it->path().string()] = time;
        }
        it.increment(error);
    }

    return times;
}

void ScriptEngine::ReloadChangedScripts(bool force) {
    if (s_scriptsPath.empty()) return;

    static std::chrono::steady_clock::time_point s_nextCheck;
    const auto now = std::chrono::steady_clock::now();
    if (!force && now < s_nextCheck) return;
    s_nextCheck = now + std::chrono::milliseconds(500);

    // Read before the import: a file saved in the meantime is seen by the next check
    FileTimes times = ScanScripts();
    if (times == s_scriptTimes) return;
    s_scriptTimes = std::move(times);

    std::cout << "[ScriptEngine] Scripts changed, reloading..." << std::endl;
    if (!ReimportModules()) return;

    DataManager::ReloadClasses();
    ScriptComponent::ReloadAll();
    std::cout << "[ScriptEngine] Scripts reloaded." << std::endl;
}

bool ScriptEngine::IsProjectModule(const py::object& module) {
    // Built-in modules have no file, and the one of a namespace package is None
    py::object file = py::getattr(module, "__file__", py::none());
    if (!py::isinstance<py::str>(file)) return false;

    std::error_code error;
    const auto path = std::filesystem::weakly_canonical(file.cast<std::string>(), error);
    if (error) return false;

    const auto mismatch = std::mismatch(s_scriptsPath.begin(), s_scriptsPath.end(), path.begin(), path.end());
    return mismatch.first == s_scriptsPath.end();
}

bool ScriptEngine::ReimportModules() {
    py::module_ importlib = py::module_::import("importlib");
    py::dict modules = py::module_::import("sys").attr("modules");

    // Removes the project modules from sys.modules and returns them
    auto extractModules = [&modules]() {
        std::vector<std::pair<py::object, py::object>> extracted;
        py::dict copy = modules.attr("copy")();

        for (auto item : copy) {
            py::object module = py::reinterpret_borrow<py::object>(item.second);
            if (!IsProjectModule(module)) continue;

            extracted.emplace_back(py::reinterpret_borrow<py::object>(item.first), module);
            modules.attr("pop")(item.first);
        }
        return extracted;
    };

    // All of them, not only the modified ones: a script that imports a class
    // must get the same one as everybody else. Python finds the right order itself.
    const auto oldModules = extractModules();

    try {
        importlib.attr("invalidate_caches")();
        for (const auto& [name, module] : oldModules) {
            // The file was deleted or renamed: only the scripts that still use it must fail
            const std::string file = py::str(module.attr("__file__"));
            if (!std::filesystem::exists(file)) continue;

            importlib.attr("import_module")(name);
        }
        return true;
    } catch (const std::exception& e) {
        ReportError("[ScriptEngine] Hot reload failed, every script keeps its old code until this is fixed", e);
    }

    extractModules();
    for (const auto& [name, module] : oldModules) {
        modules[name] = module;
    }
    return false;
}

// An enum value belongs to the class of the old module: it would not be equal to the new one anymore.
// Returns the value of the same name in the new class, or the same object.
static py::object UpdateEnumValue(const py::object& value) {
    py::object enumClass = py::type::of(value);
    if (!py::hasattr(enumClass, "__members__")) return value;

    // The qualified name also finds an enum declared inside another class
    py::dict modules = py::module_::import("sys").attr("modules");
    py::object newClass = modules.attr("get")(enumClass.attr("__module__"));
    for (auto part : enumClass.attr("__qualname__").attr("split")(".")) {
        newClass = py::getattr(newClass, part, py::none());
    }

    py::object members = py::getattr(newClass, "__members__", py::none());
    if (members.is_none()) return value;
    return members.attr("get")(value.attr("name"), value);
}

void ScriptEngine::UpdateInstance(const py::object& instance, const py::object& fresh) {
    instance.attr("__class__") = py::type::of(fresh);

    // Nothing is removed: a variable missing in __init__ may have been created by start()
    py::dict variables = instance.attr("__dict__");
    py::dict freshVariables = fresh.attr("__dict__");
    for (auto item : freshVariables) {
        if (!variables.contains(item.first)) variables[item.first] = item.second;
    }

    py::dict copy = variables.attr("copy")();
    for (auto item : copy) {
        variables[item.first] = UpdateEnumValue(py::reinterpret_borrow<py::object>(item.second));
    }
}
#endif
