#include "PrefabEditorPanel.hpp"
#include <imgui.h>
#include <rlImGui.h>
#include <iostream>
#include "extras/IconsFontAwesome6.h"

PrefabEditorPanel::PrefabEditorPanel() : m_isOpen(false), m_camera(1920.0f, 1080.0f) {
    // Create a high-res texture for the prefab view. 
    // It will be scaled down by ImGui automatically.
    m_renderTexture = LoadRenderTexture(1920, 1080);
}

PrefabEditorPanel::~PrefabEditorPanel() {
    UnloadRenderTexture(m_renderTexture);
    m_prefabScene.Clear(false);
}

bool PrefabEditorPanel::OpenPrefab(const std::string& filepath) {
    // Since your .prefab files share the exact same JSON structure as .scene files 
    // (they both have a "gameObjects" array), we can just use the Scene loader!
    // Persistent objects of the previous prefab must not survive.
    if (!m_prefabScene.LoadFromFile(filepath, false)) return false;

    m_currentFilepath = filepath;
    m_isOpen = true;
    m_savedState = m_prefabScene.Serialize();

    m_camera = EditorCamera(1920.0f, 1080.0f);

    ImGui::SetWindowFocus("Prefab Editor");
    
    std::cout << "[PrefabEditor] Opened: " << filepath << std::endl;
    return true;
}

bool PrefabEditorPanel::SavePrefab() {
    if (m_currentFilepath.empty() || !m_prefabScene.SaveToFile(m_currentFilepath)) return false;

    m_savedState = m_prefabScene.Serialize();
    return true;
}

void PrefabEditorPanel::ClosePrefab() {
    m_prefabScene.Clear(false);
    m_currentFilepath = "";
    m_isOpen = false;
}

void PrefabEditorPanel::Draw(EditorViewMode& currentViewMode) {
    if (!m_isOpen) return;

    // Process additions/deletions in the isolated scene safely, even if the window is hidden
    m_prefabScene.Flush();
    // 1. RENDER PASS (Virtual Environment)
    // We render the prefab into its dedicated texture BEFORE drawing the ImGui window
    BeginTextureMode(m_renderTexture);
        ClearBackground(DARKGRAY); // Distinct background color for prefab mode

        m_camera.Begin();
            m_prefabScene.Render();
        m_camera.End();
    EndTextureMode();

    // 2. UI PASS
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));

    // Set to false by the X button of the window
    bool keepOpen = true;

    if (ImGui::Begin("Prefab Editor", &keepOpen, ImGuiWindowFlags_MenuBar)) {
        
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
            currentViewMode = EditorViewMode::Prefab;
        }

        // --- Menu Bar ---
        if (ImGui::BeginMenuBar()) {
            if (ImGui::MenuItem(ICON_FA_FLOPPY_DISK " Save")) {
                SavePrefab();
            }
            if (ImGui::MenuItem(ICON_FA_XMARK " Close")) {
                keepOpen = false;
            }
            
            // Display filename
            ImGui::SameLine(ImGui::GetWindowWidth() - 200);
            ImGui::TextDisabled("%s", std::filesystem::path(m_currentFilepath).filename().string().c_str());
            
            ImGui::EndMenuBar();
        }

        // --- Camera & Viewport ---
        bool isHovered = ImGui::IsWindowHovered();
        m_camera.Update(isHovered);

        ImVec2 windowSize = ImGui::GetContentRegionAvail();
        
        // Draw the render texture inverted on Y (OpenGL requirement)
        Rectangle sourceRec = { 0.0f, 0.0f, (float)m_renderTexture.texture.width, -(float)m_renderTexture.texture.height };
        rlImGuiImageRect(&m_renderTexture.texture, (int)windowSize.x, (int)windowSize.y, sourceRec);
    }

    ImGui::End();
    ImGui::PopStyleVar();

    if (!keepOpen) m_closeRequested = true;
}
