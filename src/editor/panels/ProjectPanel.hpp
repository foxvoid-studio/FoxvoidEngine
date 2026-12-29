#pragma once

#ifndef STANDALONE_MODE
#include <imgui.h>
#endif

#include <filesystem>
#include <iostream>
#include <unordered_map>
#include <utility>
#include <pybind11/pybind11.h>
#include <raylib.h>
#include "scene/GameObject.hpp"

namespace fs = std::filesystem;

// Define the types of scripts we can generate
enum class ScriptType {
    Component,
    ScriptableObject
};

// File browser for the assets folder, with thumbnails.
class ProjectPanel {
    public:
        ProjectPanel() = default;
        ~ProjectPanel();
    
        void Draw(GameObject*& selectedObject, pybind11::object& selectedAsset, std::string& selectedAssetPath, const fs::path& assetsPath);

        // Returns the scene, prefab or script that the user double-clicked, once. Empty if there is none.
        // The panel does not open it: the editor may have to ask about unsaved changes first.
        fs::path TakeOpenRequest() { return std::exchange(m_openRequest, fs::path()); }

    private:
        // Recursive function to read and display the folder tree
        void DrawDirectoryNode(GameObject*& selectedObject, pybind11::object& selectedAsset, std::string& selectedAssetPath, const fs::path& path);

        // Helpers for the visual asset thumbnails
        Texture2D GetOrLoadThumbnail(const std::string& path);
        void ClearThumbnails();

        void HandleDragAndDropMove(const fs::path& targetDirectory);

        fs::path m_currentDirectory = "";

        // File waiting for TakeOpenRequest()
        fs::path m_openRequest;

        // Flags to trigger the modals safely
        bool m_requestScriptModal = false;
        bool m_requestAssetModal = false;
        bool m_requestFolderModal = false;

        // Flags for Rename and Delete modals
        bool m_requestRenameModal = false;
        bool m_requestDeleteModal = false;

        // Track which type of script the modal should generate
        ScriptType m_pendingScriptType = ScriptType::Component;

        // Buffers to pre-fill the Asset Modal
        char m_assetPrefillModule[64] = "";
        char m_assetPrefillClass[64] = "";

        // Buffer for the search bar
        char m_searchBuffer[128] = "";

        // Shared state for renaming and deleting items
        fs::path m_actionTarget = ""; 
        char m_renameBuffer[128] = "";

        // The cache storing our resized thumbnails (Path -> Texture)
        std::unordered_map<std::string, Texture2D> m_thumbnailCache;

        // Image Preview variables
        bool m_showImagePreview = false;
        Texture2D m_previewTexture = {0};
        std::string m_previewPath = "";
};
