#include "HierarchyPanel.hpp"
#include "editor/commands/CommandHistory.hpp"
#include "editor/commands/CreateObjectCommand.hpp"
#include "editor/commands/DeleteObjectCommand.hpp"
#include "editor/commands/ReparentCommand.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include "extras/IconsFontAwesome6.h"

// Recursive helper to collect a node and all its descendants into a flat list
void CollectHierarchy(GameObject* node, std::vector<GameObject*>& list) {
    if (!node) return;
    list.push_back(node);
    for (auto* child : node->GetChildren()) {
        CollectHierarchy(child, list);
    }
}

void HierarchyPanel::Draw(Scene& activeScene, GameObject*& selectedObject, HierarchyRoots* roots) {
    ImGui::Begin("Hierarchy");

    // Button to create a new root game object on the fly, in the same scene as the selected object
    if (ImGui::Button("+ Add Game Object", ImVec2(-1, 0))) {
        const bool persistent = roots && !roots->isPersistentLocked
            && activeScene.Contains(selectedObject) && selectedObject->IsPersistentInHierarchy();
        AddCreatedObject(activeScene, activeScene.CreateGameObject("New Game Object"), nullptr, persistent, selectedObject);
    }

    ImGui::Separator();

    DeferredActions actions;

    if (roots) {
        DrawSceneNode(activeScene, *roots, false, selectedObject, actions);
        DrawSceneNode(activeScene, *roots, true, selectedObject, actions);
    } else {
        DrawRootObjects(activeScene, false, selectedObject, actions);
    }

    // Empty space drop target and deselection
    ImVec2 availableSpace = ImGui::GetContentRegionAvail();

    if (availableSpace.y > 0.0f) {
        ImGui::InvisibleButton("##HierarchyEmptySpace", availableSpace);

        // Click on empty space to deselect
        if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            selectedObject = nullptr;
        }

        // Handle Drag & Drop (Dropping in empty space to UNPARENT an object)
        if (ImGui::BeginDragDropTarget()) {
            
            // Unparent an existing hierarchy object
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_GAMEOBJECT")) {
                GameObject* droppedNode = *(GameObject**)payload->Data;

                // A script may have destroyed the object while it was being dragged
                if (activeScene.Contains(droppedNode) && droppedNode->GetParent() != nullptr) {
                    // Move to the root of the same scene
                    actions.objectToMove = droppedNode;
                    actions.newParent = nullptr;
                    actions.movesToPersistent = droppedNode->IsPersistentInHierarchy();
                }
            }
            
            // Instantiate a prefab from the Content Browser, in the open scene
            AcceptPrefabDrop(activeScene, nullptr, false, selectedObject);
            ImGui::EndDragDropTarget();
        }
    }

    // Execute the move and the deletion safely outside the loop
    if (actions.objectToMove) {
        CommandHistory::AddCommand(std::make_unique<ReparentCommand>(activeScene, actions.objectToMove, actions.newParent, actions.movesToPersistent));
    }

    if (GameObject* objectToDelete = actions.objectToDelete) {
        // The descendants are deleted too. During Play, they are destroyed immediately:
        // the selection must be cleared before the other panels read it.
        if (selectedObject && selectedObject->IsInHierarchyOf(objectToDelete)) {
            selectedObject = nullptr;
        }

        CommandHistory::AddCommand(std::make_unique<DeleteObjectCommand>(activeScene, objectToDelete));
    }

    ImGui::End();
}

void HierarchyPanel::DrawSceneNode(Scene& activeScene, HierarchyRoots& roots, bool persistent, GameObject*& selectedObject, DeferredActions& actions) {
    ImGui::PushID(persistent ? "PersistentScene" : "OpenScene");

    if (persistent) {
        // Unlike the button of an object, this one changes nothing in the scene
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_Text, roots.showPersistent ? ImVec4(0.8f, 0.8f, 0.8f, 1.0f) : ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
        if (ImGui::Button(roots.showPersistent ? ICON_FA_EYE "###Visibility" : ICON_FA_EYE_SLASH "###Visibility")) {
            roots.showPersistent = !roots.showPersistent;
        }
        ImGui::PopStyleColor(2);

        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Show or hide the persistent objects in the Scene view.\nThe game is not affected.");
        ImGui::SameLine();
    }

    const bool isLocked = persistent && roots.isPersistentLocked;
    const bool isModified = persistent ? roots.isPersistentModified : roots.isSceneModified;
    const std::string name = persistent ? "Persistent" : roots.sceneName;

    const ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_Framed | ImGuiTreeNodeFlags_DefaultOpen
        | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    const bool isOpen = ImGui::TreeNodeEx("SceneNode", flags, "%s %s%s",
        isLocked ? ICON_FA_TRIANGLE_EXCLAMATION : ICON_FA_CUBES, name.c_str(), isModified ? " *" : "");

    if (isLocked) {
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("The file of the persistent scene cannot be read.\nRepair it, then double-click it in the Project panel.");
        }
    } else {
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_GAMEOBJECT")) {
                GameObject* droppedNode = *(GameObject**)payload->Data;

                // A script may have destroyed the object while it was being dragged
                if (activeScene.Contains(droppedNode)
                    && (droppedNode->GetParent() != nullptr || droppedNode->IsPersistentInHierarchy() != persistent)) {
                    actions.objectToMove = droppedNode;
                    actions.newParent = nullptr;
                    actions.movesToPersistent = persistent;
                }
            }

            AcceptPrefabDrop(activeScene, nullptr, persistent, selectedObject);
            ImGui::EndDragDropTarget();
        }

        if (ImGui::BeginPopupContextItem()) {
            if (ImGui::Selectable("Add Game Object")) {
                AddCreatedObject(activeScene, activeScene.CreateGameObject("New Game Object"), nullptr, persistent, selectedObject);
            }
            ImGui::EndPopup();
        }
    }

    if (isOpen) {
        DrawRootObjects(activeScene, persistent, selectedObject, actions);
        ImGui::TreePop();
    }

    ImGui::PopID();
}

void HierarchyPanel::DrawRootObjects(Scene& activeScene, bool persistent, GameObject*& selectedObject, DeferredActions& actions) {
    for (const auto& go : activeScene.GetGameObjects()) {
        if (go->GetParent() == nullptr && go->isPersistent == persistent) {
            DrawNode(activeScene, go.get(), selectedObject, actions);
        }
    }
}

void HierarchyPanel::AddCreatedObject(Scene& activeScene, GameObject* newObject, GameObject* parent, bool persistent, GameObject*& selectedObject) {
    if (!newObject) return;

    if (parent) newObject->SetParent(parent);
    newObject->SetPersistentInHierarchy(persistent);

    CommandHistory::AddCommand(std::make_unique<CreateObjectCommand>(activeScene, newObject));
    selectedObject = newObject;
}

void HierarchyPanel::AcceptPrefabDrop(Scene& activeScene, GameObject* parent, bool persistent, GameObject*& selectedObject) {
    const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM");
    if (!payload) return;

    const std::string droppedPath = (const char*)payload->Data;
    if (std::filesystem::path(droppedPath).extension() != ".prefab") return;

    AddCreatedObject(activeScene, activeScene.Instantiate(droppedPath), parent, persistent, selectedObject);
}

void HierarchyPanel::DrawNode(Scene& activeScene, GameObject* node, GameObject*& selectedObject, DeferredActions& actions) {
    // Render the Eye Toggle Button
    // Push an ID so multiple buttons on the same level don't conflict
    ImGui::PushID(node);

    // Pick the icon based on the state
    const char* icon = node->isActive ? ICON_FA_EYE : ICON_FA_EYE_SLASH;

    // Use a flat button (no background) for a cleaner look
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, node->isActive ? ImVec4(0.8f, 0.8f, 0.8f, 1.0f) : ImVec4(0.4f, 0.4f, 0.4f, 1.0f));

    if (ImGui::Button(icon)) {
        node->isActive = !node->isActive;
    }

    ImGui::PopStyleColor(2);
    
    // Draw the button and the tree node on the same line
    ImGui::SameLine();
    
    ImGui::PopID();
    
    ImGuiTreeNodeFlags flags = ((selectedObject == node) ? ImGuiTreeNodeFlags_Selected : 0);
    flags |= ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen;

    bool isLeaf = node->GetChildren().empty();
    if (isLeaf) {
        // If it has no children, render it as a flat leaf without an expansion arrow
        flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    }

    std::string displayName = node->name.empty() ? "<Unnamed>" : node->name;

    // Draw the tree node
    bool isOpen = ImGui::TreeNodeEx((void*)node, flags, "%s", displayName.c_str());

    // Selection
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        selectedObject = node;
    }

    // Drag & Drop SOURCE (Picking up this node)
    if (ImGui::BeginDragDropSource()) {
        ImGui::SetDragDropPayload("HIERARCHY_GAMEOBJECT", &node, sizeof(GameObject*));
        ImGui::Text("Move %s", displayName.c_str());
        ImGui::EndDragDropSource();
    }

    // Drag & Drop TARGET (Dropping ONTO this node to make a child)
    if (ImGui::BeginDragDropTarget()) {
        
        // Handle reparenting an existing GameObject
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_GAMEOBJECT")) {
            GameObject* droppedNode = *(GameObject**)payload->Data;
            
            // Safety: A node cannot be parented to itself or to its own children,
            // and a script may have destroyed the dropped one while it was being dragged
            if (activeScene.Contains(droppedNode) && !node->IsInHierarchyOf(droppedNode)) {
                actions.objectToMove = droppedNode;
                actions.newParent = node;
            }
        }

        // Handle dropping a prefab onto this node
        AcceptPrefabDrop(activeScene, node, node->IsPersistentInHierarchy(), selectedObject);
        ImGui::EndDragDropTarget();
    }

    // Context Menu (Right Click)
    if (ImGui::BeginPopupContextItem()) {
        if (ImGui::Selectable("Create Empty Child")) {
            AddCreatedObject(activeScene, activeScene.CreateGameObject("New Child"), node, node->IsPersistentInHierarchy(), selectedObject);
        }

        ImGui::Separator();

        if (ImGui::Selectable("Save as Prefab")) {
            std::filesystem::create_directories("assets/prefabs");
            
            // 1. Collect the parent and all its children
            std::vector<GameObject*> nodesToSave;
            CollectHierarchy(node, nodesToSave);

            // 2. Create a mini-scene structure
            nlohmann::json prefabJson;
            prefabJson["gameObjects"] = nlohmann::json::array();

            // 3. Serialize everyone
            for (GameObject* n : nodesToSave) {
                nlohmann::json nJson = n->Serialize();
                
                // Crucial: The absolute root of the prefab MUST have parentId = 0
                // so it doesn't try to link to its original scene parent when loaded later.
                if (n == node) {
                    nJson["parentId"] = 0;
                }
                
                prefabJson["gameObjects"].push_back(nJson);
            }

            std::string path = "assets/prefabs/" + node->name + ".prefab";
            std::ofstream file(path);

            if (file.is_open()) {
                file << prefabJson.dump(4);
                file.close();
                std::cout << "[Editor] Saved hierarchy prefab successfully: " << path << std::endl;
            } else {
                std::cerr << "[Editor] Error: Could not save prefab to " << path << std::endl;
            }
        }

        if (ImGui::Selectable("Delete Game Object")) {
            actions.objectToDelete = node;
        }
        ImGui::EndPopup();
    }

    // Render Children (Recursion)
    if (isOpen && !isLeaf) {
        // We make a temporary copy of the children vector to iterate safely, 
        // preventing iterator invalidation if the list changes during ImGui rendering.
        std::vector<GameObject*> childrenCopy = node->GetChildren();
        
        for (auto* child : childrenCopy) {
            DrawNode(activeScene, child, selectedObject, actions);
        }
        
        ImGui::TreePop(); // Close the Tree Node
    }
}
