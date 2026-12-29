#include "SceneDocument.hpp"
#include <filesystem>
#include <iostream>
#include <system_error>
#include <unordered_set>
#include <imgui.h>
#include <extras/IconsFontAwesome6.h>
#include "core/utils/ProjectSettings.hpp"

namespace {
    // Returns a path that no scene uses, for the first save of the persistent scene
    std::string FindFreePersistentPath() {
        const std::string basePath = "assets/scenes/persistent";
        std::string path = basePath + ".scene";

        std::error_code error;
        for (int i = 2; std::filesystem::exists(path, error); ++i) {
            path = basePath + "_" + std::to_string(i) + ".scene";
        }
        return path;
    }

    // Lists the IDs of the objects of a serialized scene
    std::unordered_set<uint64_t> CollectIds(const nlohmann::json& sceneState) {
        std::unordered_set<uint64_t> ids;
        for (const auto& object : sceneState["gameObjects"]) {
            ids.insert(object["id"].get<uint64_t>());
        }
        return ids;
    }
}

void SceneDocument::New(Scene& scene, std::string& currentPath) {
    scene.ClearCurrentScene();
    currentPath.clear();
    m_savedState = scene.Serialize();
}

bool SceneDocument::Open(Scene& scene, std::string& currentPath, const std::string& filepath) {
    if (!scene.ChangeScene(filepath)) return false;

    currentPath = filepath;
    m_savedState = scene.Serialize();
    return true;
}

bool SceneDocument::Save(const Scene& scene, std::string& currentPath, const std::string& filepath) {
    if (ProjectSettings::IsPersistentScene(filepath)) {
        std::cerr << "[Editor] This file is the persistent scene, another scene cannot replace it: " << filepath << std::endl;
        return false;
    }

    // If this fails, opening the file fails too and reports the error
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::path(filepath).parent_path(), error);

    if (!scene.SaveToFile(filepath)) return false;

    currentPath = filepath;
    m_savedState = scene.Serialize();
    std::cout << "[Editor] Scene saved to " << filepath << std::endl;
    return true;
}

void PersistentSceneDocument::Load(Scene& scene) {
    m_isLocked = false;

    const std::string filepath = ProjectSettings::GetPersistentScenePath();
    if (filepath.empty()) return;

    std::error_code error;
    if (!std::filesystem::exists(filepath, error) && !error) {
        std::cerr << "[Editor] The persistent scene set in project.json does not exist, saving will create it: " << filepath << std::endl;
        return;
    }

    if (!scene.AddPersistentObjects(filepath)) {
        m_isLocked = true;
        std::cerr << "[Editor] Could not read the persistent scene. Repair the file, then double-click it in the Project panel: " << filepath << std::endl;
        return;
    }
    m_savedState = scene.SerializePersistent();
}

bool PersistentSceneDocument::Save(const Scene& scene) {
    if (m_isLocked) return false;

    std::string filepath = ProjectSettings::GetPersistentScenePath();
    const bool isNewFile = filepath.empty();
    if (isNewFile) filepath = FindFreePersistentPath();

    // If this fails, opening the file fails too and reports the error
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::path(filepath).parent_path(), error);

    if (!scene.SavePersistentToFile(filepath)) return false;

    if (isNewFile) {
        ProjectSettings::SetPersistentScenePath(filepath);
        if (!ProjectSettings::Save()) {
            // Without project.json, the game would never load this file: start again at the next save
            ProjectSettings::SetPersistentScenePath("");
            std::filesystem::remove(filepath, error);
            return false;
        }
        std::cout << "[Editor] Persistent scene created and added to project.json: " << filepath << std::endl;
    }

    m_savedState = scene.SerializePersistent();
    return true;
}

bool PersistentSceneDocument::HasExchangedObjects(const nlohmann::json& persistentState, const nlohmann::json& sceneState, const nlohmann::json& savedSceneState) const {
    if (!IsModified(persistentState)) return false;

    const auto persistentIds = CollectIds(persistentState);
    const auto savedPersistentIds = CollectIds(m_savedState);

    // Moved to the persistent scene: the file of the open scene still contains the object
    for (uint64_t id : CollectIds(savedSceneState)) {
        if (persistentIds.contains(id) && !savedPersistentIds.contains(id)) return true;
    }

    // Moved to the open scene: the file of the persistent scene still contains the object
    for (uint64_t id : CollectIds(sceneState)) {
        if (savedPersistentIds.contains(id) && !persistentIds.contains(id)) return true;
    }
    return false;
}

std::string PersistentSceneDocument::GetFilename() const {
    return std::filesystem::path(ProjectSettings::GetPersistentScenePath()).filename().string();
}

void SceneNameField::Draw() {
    ImGui::InputText("Scene Name", m_name, IM_ARRAYSIZE(m_name));

    if (IsEmpty()) return;

    if (ProjectSettings::IsPersistentScene(GetPath())) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), ICON_FA_TRIANGLE_EXCLAMATION " This name is used by the persistent scene.");
    }
    else if (FileExists()) {
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), ICON_FA_TRIANGLE_EXCLAMATION " This scene already exists. Its content will be replaced.");
    }
}

bool SceneNameField::IsValid() const {
    return !IsEmpty() && !ProjectSettings::IsPersistentScene(GetPath());
}

bool SceneNameField::FileExists() const {
    std::error_code error;
    return std::filesystem::exists(GetPath(), error);
}

std::string SceneNameField::GetPath() const {
    return std::string("assets/scenes/") + m_name + ".scene";
}
