#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <nlohmann/json.hpp>
#include <pybind11/pybind11.h>

namespace py = pybind11;

// Data asset defined in Python, edited in the Inspector and saved as JSON.
class [[gnu::visibility("default")]] ScriptableObject {
    public:
        virtual ~ScriptableObject() = default;

        std::string assetId = "";

        // UUID of the .asset file, used by the references. 0 when it has no file in the assets folder.
        uint64_t assetUUID = 0;

        std::string name = "New Scriptable Object";

        std::string scriptName = "";
        std::string className = "";

#ifndef STANDALONE_MODE
        // Dynamically inspects the Python object and draws its variables
        virtual void OnInspector();
#endif

        virtual nlohmann::json Serialize() const;
        virtual void Deserialize(const nlohmann::json& j);

    private:
        // References whose asset could not be loaded. Python sees None, and Serialize() writes
        // them back as long as the value is still None, so that saving does not lose them.
        std::map<std::string, nlohmann::json> m_missingReferences;

        // Same thing for the lists: variable, then position in the list
        std::map<std::string, std::map<size_t, nlohmann::json>> m_missingListItems;
};
