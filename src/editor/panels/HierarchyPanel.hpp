#pragma once

#ifndef STANDALONE_MODE
#include <imgui.h>
#endif

#include "scene/Scene.hpp"
#include "scene/GameObject.hpp"

// Tree of the GameObjects, with drag and drop.
class HierarchyPanel {
    public:
        void Draw(Scene& activeScene, GameObject*& selectedObject);

    private:
        // Resursive helper to draw a GameObject and all its children
        void DrawNode(Scene& activeScene, GameObject* node, GameObject*& selectedObject, GameObject*& objectToDelete);
};
