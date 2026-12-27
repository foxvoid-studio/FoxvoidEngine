#pragma once

#include "scene/Component.hpp"
#include "core/utils/UUID.hpp"
#include <string>
#include <pybind11/pybind11.h>
#include <nlohmann/json.hpp>
#include <filesystem>

namespace py = pybind11;

// Attaches a Python class to a GameObject, forwards engine events to it and hot-reloads it.
class [[gnu::visibility("default")]] ScriptComponent : public Component {
    public:
        ScriptComponent() = default;
        ~ScriptComponent() override;

        // Legacy constructor for backward compatibility
        ScriptComponent(const std::string& moduleName, const std::string& className);
        
        void Start() override;
        void Update(float deltaTime) override;
        void FixedUpdate(float fixedDeltaTime) override;
        void LateUpdate(float deltaTime) override;
        void OnCollision(const Collision2D& collision) override;
        
        // Receive animation events and pass them to python
        void OnAnimationEvent(const std::string& eventName) override;

        void OnGUIClick(const std::string& buttonName) override;

        // Replaces the current instance with a new one. An empty className selects the first class
        // of the file. If the script cannot be loaded, the component is left without an instance.
        void LoadScript(UUID scriptUUID, const std::string& className);

        py::object GetInstance() const;
        std::string GetName() const override;

#ifndef STANDALONE_MODE
        void OnInspector() override;
#endif

        nlohmann::json Serialize() const override;
        void Deserialize(const nlohmann::json& j) override;

    private:
        void HotReload();

        // Detaches the Python instance from its GameObject, then drops it
        void ReleaseInstance();

        // Writes m_savedProperties into the Python instance, then clears them
        void ApplySavedProperties();

#ifndef STANDALONE_MODE
        // Undoable change of script or class, from the inspector
        void ChangeScript(UUID scriptUUID, const std::string& className);
#endif

        // The UUID linking this component to its .py file on disk
        UUID m_scriptUUID = 0;

        // Cached strings to maintain performance and feed Python's importlib
        std::string m_scriptName;
        std::string m_className;
        std::string m_scriptFilePath;

        py::object m_instance; 

        // Properties waiting for an instance. They are kept while the script cannot be loaded,
        // so that saving the scene does not lose them.
        nlohmann::json m_savedProperties;
        std::filesystem::file_time_type m_lastWriteTime;
};
