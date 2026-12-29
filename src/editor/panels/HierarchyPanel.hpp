#pragma once

#ifndef STANDALONE_MODE
#include <imgui.h>
#endif

#include <string>
#include "scene/Scene.hpp"
#include "scene/GameObject.hpp"

// What the root nodes of the HierarchyPanel display: the open scene and the persistent scene.
struct HierarchyRoots {
    std::string sceneName;
    bool isSceneModified = false;
    bool isPersistentModified = false;

    // The file of the persistent scene cannot be read: nothing can be added to it
    bool isPersistentLocked = false;

    // Visibility of the persistent objects in the Scene view, changed by the button of the node
    bool& showPersistent;
};

// Tree of the GameObjects, with drag and drop.
class HierarchyPanel {
    public:
        // Without roots, the objects are displayed directly. Used for a prefab.
        void Draw(Scene& activeScene, GameObject*& selectedObject, HierarchyRoots* roots);

    private:
        // Changes to the list of objects, applied once the tree is drawn
        struct DeferredActions {
            GameObject* objectToDelete = nullptr;

            GameObject* objectToMove = nullptr;
            GameObject* newParent = nullptr;
            bool movesToPersistent = false;
        };

        // Draws the node of a scene, then its objects
        void DrawSceneNode(Scene& activeScene, HierarchyRoots& roots, bool persistent, GameObject*& selectedObject, DeferredActions& actions);

        // Draws the objects without a parent, and their descendants
        void DrawRootObjects(Scene& activeScene, bool persistent, GameObject*& selectedObject, DeferredActions& actions);

        // Recursive helper to draw a GameObject and all its children
        void DrawNode(Scene& activeScene, GameObject* node, GameObject*& selectedObject, DeferredActions& actions);

        // Attaches an object that was just created, selects it and makes its creation undoable.
        // Does nothing if the object is null.
        void AddCreatedObject(Scene& activeScene, GameObject* newObject, GameObject* parent, bool persistent, GameObject*& selectedObject);

        // Creates the prefab dropped on the last drop target, if there is one
        void AcceptPrefabDrop(Scene& activeScene, GameObject* parent, bool persistent, GameObject*& selectedObject);
};
