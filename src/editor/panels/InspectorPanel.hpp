#pragma once

#ifndef STANDALONE_MODE
#include <imgui.h>
#endif

#include "scene/GameObject.hpp"
#include "scene/ComponentRegistry.hpp"

// Edits the selected GameObject or ScriptableObject.
class InspectorPanel {
    public:
        void Draw(GameObject*& selectedObject, py::object& selectedAsset, std::string& selectedAssetPath);
};
