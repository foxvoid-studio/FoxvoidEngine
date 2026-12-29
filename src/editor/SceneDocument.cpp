#include "SceneDocument.hpp"
#include <filesystem>
#include <iostream>
#include <system_error>
#include <imgui.h>
#include <extras/IconsFontAwesome6.h>

void SceneDocument::New(Scene& scene, std::string& currentPath) {
    // Persistent objects belong to the previous scene too
    scene.Clear(false);
    currentPath.clear();
    m_savedState = scene.Serialize();
}

bool SceneDocument::Open(Scene& scene, std::string& currentPath, const std::string& filepath) {
    if (!scene.LoadFromFile(filepath, false)) return false;

    currentPath = filepath;
    m_savedState = scene.Serialize();
    return true;
}

bool SceneDocument::Save(const Scene& scene, std::string& currentPath, const std::string& filepath) {
    // If this fails, opening the file fails too and reports the error
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::path(filepath).parent_path(), error);

    if (!scene.SaveToFile(filepath)) return false;

    currentPath = filepath;
    m_savedState = scene.Serialize();
    std::cout << "[Editor] Scene saved to " << filepath << std::endl;
    return true;
}

void SceneNameField::Draw() {
    ImGui::InputText("Scene Name", m_name, IM_ARRAYSIZE(m_name));

    if (!IsEmpty() && FileExists()) {
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), ICON_FA_TRIANGLE_EXCLAMATION " This scene already exists. Its content will be replaced.");
    }
}

bool SceneNameField::FileExists() const {
    std::error_code error;
    return std::filesystem::exists(GetPath(), error);
}

std::string SceneNameField::GetPath() const {
    return std::string("assets/scenes/") + m_name + ".scene";
}
