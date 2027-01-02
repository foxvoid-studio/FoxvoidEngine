#include "DataManager.hpp"
#include "ScriptableObject.hpp"
#include "ScriptEngine.hpp"
#include "core/assets/AssetRegistry.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <nlohmann/json.hpp>

// Initialize the static cache
std::unordered_map<std::string, py::object> DataManager::s_assetCache;

namespace {
    // Scripts use relative paths and the AssetRegistry its own ones: the same file must have one key
    std::string GetCacheKey(const std::string& filepath) {
        return std::filesystem::absolute(filepath).lexically_normal().string();
    }

    // Returns 0 outside of the assets folder: a saved game must not get a .meta file
    uint64_t GetAssetUUID(const std::string& filepath) {
        if (!AssetRegistry::IsInAssetsDirectory(filepath)) return 0;
        return AssetRegistry::GetUUIDForPath(filepath);
    }
}

py::object DataManager::LoadAsset(const std::string& filepath) {
    const std::string cacheKey = GetCacheKey(filepath);

    // 1. Check if the asset is already loaded in memory
    const auto cached = s_assetCache.find(cacheKey);
    if (cached != s_assetCache.end()) return cached->second;

    // 2. Read the .asset (JSON) file: from data.pak in an exported game, from disk otherwise
    nlohmann::json j;
    try {
        if (AssetRegistry::IsPacked()) {
            const std::vector<unsigned char> data = AssetRegistry::GetFileData(filepath);
            if (data.empty()) {
                std::cerr << "[DataManager] Failed to open asset file: " << filepath << std::endl;
                return py::none();
            }
            j = nlohmann::json::parse(data.begin(), data.end());
        } else {
            std::ifstream file(filepath);
            if (!file.is_open()) {
                std::cerr << "[DataManager] Failed to open asset file: " << filepath << std::endl;
                return py::none();
            }
            file >> j;
        }
    } catch (const nlohmann::json::parse_error& e) {
        std::cerr << "[DataManager] JSON Parse Error in " << filepath << ": " << e.what() << std::endl;
        return py::none();
    }

    try {
        // 3. Extract the Python script/class names
        const std::string scriptName = j.value("scriptName", "");
        const std::string className = j.value("className", "");

        if (scriptName.empty() || className.empty()) {
            std::cerr << "[DataManager] Invalid asset data (missing scriptName or className): " << filepath << std::endl;
            return py::none();
        }

        // 4. Instantiate the Python class
        py::module_ mod = py::module_::import(scriptName.c_str());
        py::object pyInstance = mod.attr(className.c_str())();

        // Cast to C++ ScriptableObject pointer to call Deserialize
        ScriptableObject* nativeObj = pyInstance.cast<ScriptableObject*>();
        nativeObj->assetUUID = GetAssetUUID(filepath);

        // 5. Store in cache before reading the variables: two assets may reference each other
        s_assetCache[cacheKey] = pyInstance;
        nativeObj->Deserialize(j);
        return pyInstance;

    } catch (const std::exception& e) {
        s_assetCache.erase(cacheKey);
        std::cerr << "[DataManager] Failed to instantiate Python asset from " << filepath << ":\n" << e.what() << std::endl;
        return py::none();
    }
}

void DataManager::SaveAsset(py::object asset, const std::string& filepath) {
    if (asset.is_none()) return;

    try {
        ScriptableObject* nativeObj = asset.cast<ScriptableObject*>();
        if (nativeObj) {
            // An asset created by a script does not know its class yet, and could not be loaded again
            if (nativeObj->className.empty()) {
                const py::object type = py::type::of(asset);
                nativeObj->scriptName = py::str(type.attr("__module__"));
                nativeObj->className = py::str(type.attr("__name__"));
            }

            nlohmann::json j = nativeObj->Serialize();

            std::ofstream file(filepath);
            if (file.is_open()) {
                // Save with 4 spaces indentation for readability
                file << j.dump(4);
                file.close();

                // An asset created by a script: other assets can reference it from now on
                if (nativeObj->assetUUID == 0) nativeObj->assetUUID = GetAssetUUID(filepath);
            } else {
                std::cerr << "[DataManager] Failed to write to asset file: " << filepath << std::endl;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[DataManager] Error saving asset to " << filepath << ":\n" << e.what() << std::endl;
    }
}

void DataManager::ClearCache() {
    s_assetCache.clear();
}

#ifndef STANDALONE_MODE
void DataManager::ReloadClasses() {
    // A copy, because the constructor of an asset may load another one
    const auto assets = s_assetCache;

    for (const auto& [filepath, asset] : assets) {
        try {
            const ScriptableObject* nativeObj = asset.cast<ScriptableObject*>();
            py::module_ mod = py::module_::import(nativeObj->scriptName.c_str());
            py::object fresh = mod.attr(nativeObj->className.c_str())();

            // The same object is kept: scripts and the Inspector may point to it
            ScriptEngine::UpdateInstance(asset, fresh);

            // An asset only has the variables of its __init__: the other ones must not be saved anymore
            py::dict variables = asset.attr("__dict__");
            py::dict freshVariables = fresh.attr("__dict__");
            py::dict copy = variables.attr("copy")();
            for (auto item : copy) {
                const std::string key = py::str(item.first);
                if (key.rfind("_", 0) != 0 && !freshVariables.contains(item.first)) variables.attr("pop")(item.first);
            }
        } catch (const std::exception& e) {
            ScriptEngine::ReportError("[DataManager] Hot reload failed, this asset keeps its old class: " + filepath, e);
        }
    }
}
#endif
