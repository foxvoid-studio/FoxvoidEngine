#include "Editor.hpp"
#include "extras/IconsFontAwesome6.h"
#include "graphics/renderers/TileMap.hpp"
#include "physics/PhysicsEngine.hpp"
#include <iostream>
#include <utility>
#include "core/utils/ProjectSettings.hpp"
#include "core/assets/AssetRegistry.hpp"
#include "scripting/ScriptEngine.hpp"
#include "input/InputManager.hpp"
#include "core/GameStateManager.hpp"
#include "core/Engine.hpp"
#include "editor/build/Build.hpp"

#ifndef STANDALONE_MODE
#include <imgui.h>
#include <rlImGui.h>
#include "ImGuizmo.h"
#endif

namespace {
    // Called by rlImGuiSetup() instead of its built-in font loading.
    // Loading our own fonts here prevents rlImGui from calling AddFontDefault(),
    // whose bitmap/vector heuristic would no longer match once our 28px font
    // becomes the default (ImGui 1.93+ reports this as a user error).
    void LoadEditorFonts() {
        ImGuiIO& io = ImGui::GetIO();

        const float baseFontSize = 28.0f;
        ImFont* font = io.Fonts->AddFontFromFileTTF("assets/fonts/Roboto-Regular.ttf", baseFontSize);
        io.FontDefault = font;

        const float iconFontSize = baseFontSize * 0.8f;
        ImFontConfig config;
        config.MergeMode = true;
        config.PixelSnapH = true;
        config.GlyphMinAdvanceX = iconFontSize;
        static const ImWchar icon_ranges[] = { ICON_MIN_FA, ICON_MAX_16_FA, 0 };
        io.Fonts->AddFontFromFileTTF("assets/fonts/fa-solid-900.ttf", iconFontSize, &config, icon_ranges);
    }
}

Editor::Editor(int windowWidth, int windowHeight) {
    // By default, raylib closes the window when Escape is pressed
    SetExitKey(KEY_NULL);

    // Initialize Console Redirects
    m_coutRedirect = std::make_unique<ConsoleSink>(std::cout, LogLevel::Info, m_console);
    m_cerrRedirect = std::make_unique<ConsoleSink>(std::cerr, LogLevel::Error, m_console);

    // Initialize ImGui (fonts are loaded by our callback, not by rlImGui's defaults)
    rlImGuiSetLoadFontsCallback(LoadEditorFonts);
    rlImGuiSetup(true); 
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    m_imguiIniPath = (std::filesystem::current_path() / "imgui.ini").string();
    ImGui::GetIO().IniFilename = m_imguiIniPath.c_str();

    ApplyModernTheme();

    // Create Editor Resources
    m_sceneTexture = LoadRenderTexture(windowWidth, windowHeight);
    m_editorCamera = std::make_unique<EditorCamera>((float)windowWidth, (float)windowHeight);
}

Editor::~Editor() {
    // First: the export thread uses static data that must not be destroyed before it ends
    Build::Shutdown();
    rlImGuiShutdown();
    UnloadRenderTexture(m_sceneTexture);
}

void Editor::Draw(Scene& activeScene, RenderTexture2D& gameTexture, bool& isRunning, std::string& currentScenePath, nlohmann::json& sceneBackup) {
    // Hub interception
    // If no project is loaded, only draw the Hub. Stop the rest of the editor rendering.
    if (!m_isProjectLoaded) {
        rlImGuiBegin();
            if (m_projectHub.Draw()) {
                OnProjectLoaded();
            }
        rlImGuiEnd();

        // Nothing is open yet
        if (m_quitRequested) isRunning = false;
        return;
    }
    
    // A script may have destroyed the selected object since the last frame
    ValidateSelection(activeScene);

    // Pass 1: Render the Scene View (what the editor sees)
    BeginTextureMode(m_sceneTexture);
        ClearBackground(Color{ 40, 40, 40, 255 });
        
        m_editorCamera->Begin();
            if (m_showGlobalGrid) m_editorCamera->DrawGrid(100, 50.0f);

            activeScene.Render();    
            PhysicsEngine::RenderDebug(activeScene);

            if (m_selectedObject) {
                if (auto tilemap = m_selectedObject->GetComponent<TileMap>()) {
                    tilemap->RenderGrid();
                }
            }
        m_editorCamera->End();
        activeScene.RenderHUD();
    EndTextureMode();

    // Pass 2: Render the ImGui Interface
    rlImGuiBegin();
        ImGuizmo::BeginFrame();
        ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport()); 

        m_mainMenuBar.Draw(activeScene, currentScenePath, m_sceneDocument, !m_codeEditorPanel.IsFocused(), m_quitRequested, m_inputSettingsPanel, m_gameStatePanel, m_showGlobalGrid);

        // An undo or a redo may have removed the selected object from the scene
        ValidateSelection(activeScene);

        m_inputSettingsPanel.Draw();
        m_gameStatePanel.Draw();

        TileMap* activeTileMap = m_selectedObject ? m_selectedObject->GetComponent<TileMap>() : nullptr;
        // Pass the new active tool state to the Palette Panel
        m_tilePalettePanel.Draw(m_selectedTileID, m_selectedLayer, m_currentTileTool, activeTileMap);

        m_toolbarPanel.Draw(activeScene, m_selectedObject, sceneBackup, m_currentViewMode);
        
        // Pass the new active tool state to the Scene View Panel
        m_sceneViewPanel.Draw(m_sceneTexture, *m_editorCamera, activeScene, m_selectedObject, m_selectedTileID, m_selectedLayer, m_currentTileTool, m_currentViewMode);
        
        m_gameViewPanel.Draw(gameTexture, m_currentViewMode);
        m_codeEditorPanel.Draw(m_currentViewMode);

        // Keep track of the selected object before drawing the hierarchy
        GameObject* prevSelectedObject = m_selectedObject;

        if (m_prefabPanel.IsOpen()) {
            m_prefabPanel.Draw(m_currentViewMode);
        }

        if (m_currentViewMode == EditorViewMode::Prefab && m_prefabPanel.IsOpen()) {
            m_hierarchyPanel.Draw(m_prefabPanel.GetPrefabScene(), m_selectedObject);
        }
        else {
            m_hierarchyPanel.Draw(activeScene, m_selectedObject);
        }
        
        // UX LOGIC: If the user just clicked a new GameObject in the Hierarchy, 
        // we must clear the selected Asset to prioritize the Scene Object in the Inspector!
        if (m_selectedObject != prevSelectedObject && m_selectedObject != nullptr) {
            m_selectedAsset = pybind11::none();
        }

        m_console.Draw("Console");
        m_inspectorPanel.Draw(m_selectedObject, m_selectedAsset, m_selectedAssetPath);
        m_projectPanel.Draw(m_selectedObject, m_selectedAsset, m_selectedAssetPath, m_assetsPath);
        m_performancePanel.Draw(activeScene);

        // After the panels: these can destroy the objects that they were displaying
        HandleRequests(activeScene, isRunning, currentScenePath, sceneBackup);
        m_unsavedChangesDialog.Draw();

    rlImGuiEnd();

    // Opening another prefab destroys the objects of the previous one: check before reading the ID
    m_selectedObjectId = IsSelectionAlive(activeScene) ? m_selectedObject->id : 0;
}

void Editor::HandleRequests(Scene& activeScene, bool& isRunning, std::string& currentScenePath, const nlohmann::json& sceneBackup) {
    if (m_mainMenuBar.TakeNewSceneRequest()) {
        std::vector<UnsavedDocument> documents;
        AddUnsavedScene(documents, activeScene, currentScenePath, sceneBackup);

        m_unsavedChangesDialog.Ask(std::move(documents), [this, &activeScene, &currentScenePath] {
            m_selectedObject = nullptr;
            m_sceneDocument.New(activeScene, currentScenePath);
        });
    }

    const std::filesystem::path pathToOpen = m_projectPanel.TakeOpenRequest();
    if (!pathToOpen.empty()) {
        HandleOpenRequest(pathToOpen, activeScene, currentScenePath, sceneBackup);
    }

    if (m_prefabPanel.TakeCloseRequest()) {
        std::vector<UnsavedDocument> documents;
        AddUnsavedPrefab(documents);

        m_unsavedChangesDialog.Ask(std::move(documents), [this] {
            m_selectedObject = nullptr;
            m_prefabPanel.ClosePrefab();
        });
    }

    // Last: quitting replaces any other question
    if (m_quitRequested) {
        m_quitRequested = false;

        // Nothing to confirm if the user has already cancelled the export
        if (Build::IsBuilding() && !Build::IsCancelRequested()) {
            m_mainMenuBar.AskQuitConfirmation();
            return;
        }

        std::vector<UnsavedDocument> documents;
        AddUnsavedScene(documents, activeScene, currentScenePath, sceneBackup);
        AddUnsavedPrefab(documents);
        AddUnsavedScript(documents);

        m_unsavedChangesDialog.Ask(std::move(documents), [&isRunning] { isRunning = false; });
    }
}

void Editor::HandleOpenRequest(const std::filesystem::path& path, Scene& activeScene, std::string& currentScenePath, const nlohmann::json& sceneBackup) {
    std::vector<UnsavedDocument> documents;

    if (path.extension() == ".scene") {
        if (Engine::Get()->IsPlaying()) {
            std::cerr << "[Editor] Stop the game before opening a scene." << std::endl;
            return;
        }

        AddUnsavedScene(documents, activeScene, currentScenePath, sceneBackup);
        m_unsavedChangesDialog.Ask(std::move(documents), [this, path, &activeScene, &currentScenePath] {
            if (m_sceneDocument.Open(activeScene, currentScenePath, path.string())) m_selectedObject = nullptr;
        });
    }
    else if (path.extension() == ".prefab") {
        AddUnsavedPrefab(documents);
        m_unsavedChangesDialog.Ask(std::move(documents), [this, path] {
            if (m_prefabPanel.OpenPrefab(path.string())) m_currentViewMode = EditorViewMode::Prefab;
        });
    }
    else if (path.extension() == ".py") {
        AddUnsavedScript(documents);
        m_unsavedChangesDialog.Ask(std::move(documents), [this, path] {
            m_codeEditorPanel.OpenFile(path, m_currentViewMode);
        });
    }
}

void Editor::AddUnsavedScene(std::vector<UnsavedDocument>& documents, Scene& activeScene, std::string& currentScenePath, const nlohmann::json& sceneBackup) {
    // During Play, the edited scene is the backup that Stop will restore
    const bool isPlaying = Engine::Get()->IsPlaying();
    if (!m_sceneDocument.IsModified(isPlaying ? sceneBackup : activeScene.Serialize())) return;

    const std::string& path = isPlaying ? m_toolbarPanel.GetScenePathBeforePlay() : currentScenePath;

    UnsavedDocument document;
    document.needsSceneName = path.empty();
    document.label = "Scene: " + (path.empty() ? std::string("(new scene)") : std::filesystem::path(path).filename().string());
    document.save = [this, &activeScene, &currentScenePath, &sceneBackup](const std::string& newScenePath) {
        // Restores the edited scene and its path
        if (Engine::Get()->IsPlaying()) {
            m_toolbarPanel.Stop(activeScene, m_selectedObject, sceneBackup, m_currentViewMode);
        }

        // A copy: Save changes currentScenePath
        const std::string filepath = newScenePath.empty() ? currentScenePath : newScenePath;
        return m_sceneDocument.Save(activeScene, currentScenePath, filepath);
    };
    documents.push_back(std::move(document));
}

void Editor::AddUnsavedPrefab(std::vector<UnsavedDocument>& documents) {
    if (!m_prefabPanel.IsModified()) return;

    UnsavedDocument document;
    document.label = "Prefab: " + std::filesystem::path(m_prefabPanel.GetFilepath()).filename().string();
    document.save = [this](const std::string&) { return m_prefabPanel.SavePrefab(); };
    documents.push_back(std::move(document));
}

void Editor::AddUnsavedScript(std::vector<UnsavedDocument>& documents) {
    if (!m_codeEditorPanel.IsModified()) return;

    UnsavedDocument document;
    document.label = "Script: " + m_codeEditorPanel.GetFilePath().filename().string();
    document.save = [this](const std::string&) { return m_codeEditorPanel.SaveFile(); };
    documents.push_back(std::move(document));
}

bool Editor::IsSelectionAlive(const Scene& activeScene) {
    return activeScene.Contains(m_selectedObject) || m_prefabPanel.GetPrefabScene().Contains(m_selectedObject);
}

void Editor::ValidateSelection(const Scene& activeScene) {
    if (!IsSelectionAlive(activeScene) || m_selectedObject->id != m_selectedObjectId) {
        m_selectedObject = nullptr;
    }
}

void Editor::OnProjectLoaded() {
    m_isProjectLoaded = true;

    // Update the Raylib window title to match the project name
    std::string title = ProjectSettings::GetProjectName() + " - Foxvoid Engine";
    SetWindowTitle(title.c_str());

    // Apply the project's resolution to the Engine
    if (Engine::Get()) {
        Engine::Get()->UpdateResolution(
            ProjectSettings::GetWindowWidth(), 
            ProjectSettings::GetWindowHeight()
        );
    }

    // Pass the correct assets path to the ProjectPanel
    m_assetsPath = ProjectSettings::GetAssetsPath();

    // Initialize the global Asset Registry to map all UUIDs to their file paths
    AssetRegistry::Initialize(m_assetsPath);

    // Change the OS Current Working Directory
    // This forces Raylib to look for "assets/..." inside the project folder,
    // rather than the engine's build folder.
    std::filesystem::current_path(ProjectSettings::GetProjectRoot());
    std::cout << "[Editor] Working directory changed to: " << std::filesystem::current_path().string() << std::endl;

    // Register the project's script folder in Python
    // This allows Pybind11 to find and import the user's Python components
    ScriptEngine::AddScriptPath(ProjectSettings::GetAssetsPath() / "scripts");

    // Load Project-Specific Settings
    // We construct the absolute paths using our ProjectSettings manager
    std::filesystem::path settingsPath = ProjectSettings::GetAssetsPath() / "settings";

    InputManager::Load((settingsPath / "inputs.json").string());
    GameStateManager::Load((settingsPath / "globals.json").string());

    std::cout << "[Editor] Project settings loaded." << std::endl;
}

void Editor::ApplyModernTheme() {
    // Get the global ImGui style instance
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    // =========================================================
    // 1. GEOMETRY (Rounding & Borders)
    // =========================================================
    // Soften all corners to remove the blocky 90s look
    style.WindowRounding    = 6.0f;
    style.ChildRounding     = 4.0f;
    style.FrameRounding     = 4.0f;
    style.PopupRounding     = 4.0f;
    style.ScrollbarRounding = 4.0f;
    style.GrabRounding      = 3.0f;
    style.TabRounding       = 4.0f;

    // Remove harsh borders to make the UI look flat and modern
    style.WindowBorderSize  = 0.0f;
    style.FrameBorderSize   = 0.0f;
    style.PopupBorderSize   = 1.0f; // Keep a small border for popups so they don't blend in

    // =========================================================
    // 2. COLORS (Sleek Dark Theme with Orange Accent)
    // =========================================================
    // Backgrounds (Dark gradients)
    colors[ImGuiCol_WindowBg]           = ImVec4(0.12f, 0.12f, 0.12f, 1.0f);
    colors[ImGuiCol_ChildBg]            = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
    colors[ImGuiCol_PopupBg]            = ImVec4(0.08f, 0.08f, 0.08f, 0.94f);
    
    // Inputs and Frames (Buttons, Text boxes)
    colors[ImGuiCol_FrameBg]            = ImVec4(0.20f, 0.20f, 0.20f, 1.0f);
    colors[ImGuiCol_FrameBgHovered]     = ImVec4(0.30f, 0.30f, 0.30f, 1.0f);
    colors[ImGuiCol_FrameBgActive]      = ImVec4(0.40f, 0.40f, 0.40f, 1.0f);
    
    // Window Headers (Title bars)
    colors[ImGuiCol_TitleBg]            = ImVec4(0.09f, 0.09f, 0.09f, 1.0f);
    colors[ImGuiCol_TitleBgActive]      = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
    
    // Tabs (Docking space)
    colors[ImGuiCol_Tab]                = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
    colors[ImGuiCol_TabHovered]         = ImVec4(0.30f, 0.30f, 0.30f, 1.0f);
    colors[ImGuiCol_TabSelected]        = ImVec4(0.25f, 0.25f, 0.25f, 1.0f);
    colors[ImGuiCol_TabDimmed]          = ImVec4(0.10f, 0.10f, 0.10f, 1.0f);
    colors[ImGuiCol_TabDimmedSelected]  = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
    
    // Standard Buttons
    colors[ImGuiCol_Button]             = ImVec4(0.25f, 0.25f, 0.25f, 1.0f);
    colors[ImGuiCol_ButtonHovered]      = ImVec4(0.35f, 0.35f, 0.35f, 1.0f);
    colors[ImGuiCol_ButtonActive]       = ImVec4(0.45f, 0.45f, 0.45f, 1.0f);
    
    // --- ACCENT COLOR (Foxvoid Orange) ---
    // This color is used for Checkboxes, Sliders, and active elements
    ImVec4 accentColor          = ImVec4(0.90f, 0.45f, 0.10f, 1.0f); 
    ImVec4 accentHovered        = ImVec4(1.00f, 0.55f, 0.20f, 1.0f);
    
    colors[ImGuiCol_CheckMark]          = accentColor;
    colors[ImGuiCol_SliderGrab]         = accentColor;
    colors[ImGuiCol_SliderGrabActive]   = accentHovered;
    colors[ImGuiCol_Header]             = ImVec4(0.30f, 0.30f, 0.30f, 1.0f); // Used for CollapsingHeaders
    colors[ImGuiCol_HeaderHovered]      = ImVec4(0.40f, 0.40f, 0.40f, 1.0f);
    colors[ImGuiCol_HeaderActive]       = ImVec4(0.45f, 0.45f, 0.45f, 1.0f);
}
