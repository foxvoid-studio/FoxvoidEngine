#pragma once

#include "scene/Component.hpp"
#include "core/utils/UUID.hpp"
#include <string>
#include <pybind11/pybind11.h>
#include <nlohmann/json.hpp>
#include <vector>

namespace py = pybind11;

// Attaches a Python class to a GameObject and forwards engine events to it.
class [[gnu::visibility("default")]] ScriptComponent : public Component {
    public:
        ScriptComponent();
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

        // Applies the new classes to every living component, after a reload of the scripts
        static void ReloadAll();
#endif

        nlohmann::json Serialize() const override;
        void Deserialize(const nlohmann::json& j) override;

    private:
        // Creates an object of the current class, linked to the GameObject. Throws if it fails.
        py::object CreateInstance() const;

        // Detaches a Python instance from its GameObject, then drops it
        static void ReleaseInstance(py::object& instance);

        // Writes m_savedProperties into the Python instance, then clears them
        void ApplySavedProperties();

#ifndef STANDALONE_MODE
        // During Play, the instance keeps its state and only changes its class.
        // Otherwise it is created again, with the values of the Inspector.
        void Reload();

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

        // True once Start() was called for the current script, even if it could not be loaded
        bool m_hasStarted = false;

#ifndef STANDALONE_MODE
        // Every living component: scenes, open prefab and undo history
        static std::vector<ScriptComponent*> s_components;
#endif
};
