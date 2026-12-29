#pragma once

#ifndef STANDALONE_MODE
#include <imgui.h>
#include <TextEditor.h>
#endif

#include <string>
#include <filesystem>
#include "editor/EditorViewMode.hpp"

// Built-in script editor.
class CodeEditorPanel {
    public:
        CodeEditorPanel();
        ~CodeEditorPanel() = default;

        void Draw(EditorViewMode& currentViewMode);

        // Load a python file into the editor
        void OpenFile(const std::filesystem::path& path, EditorViewMode& currentViewMode);

        // Save the current text buffer back to disk. Returns false on failure.
        bool SaveFile();

        // Checks if the open file has unsaved changes
        bool IsModified() const { return m_isModified; }

        // Checks if the panel had the focus on the last frame.
        // Its shortcuts then replace those of the scene.
        bool IsFocused() const { return m_isFocused; }

        const std::filesystem::path& GetFilePath() const { return m_currentFilePath; }

    private:
        TextEditor m_editor;
        std::filesystem::path m_currentFilePath;

        // The text as it was after the last open or save
        std::string m_savedText;
        bool m_isModified = false;

        bool m_isFocused = false;
};
