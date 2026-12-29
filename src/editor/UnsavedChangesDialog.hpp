#pragma once

#include <functional>
#include <string>
#include <vector>
#include "editor/SceneDocument.hpp"

// A document with unsaved changes, listed by UnsavedChangesDialog.
struct UnsavedDocument {
    std::string label;

    // The scene has no file yet: the dialog asks for a name and passes the path to save()
    bool needsSceneName = false;

    // Returns false if the document could not be saved. The path is empty unless needsSceneName is set.
    std::function<bool(const std::string& newScenePath)> save;
};

// Asks what to do with unsaved changes before an action that would lose them.
class UnsavedChangesDialog {
    public:
        // Runs the action immediately if there is nothing to save.
        // Otherwise it runs once the user has saved or discarded the changes, and never if they cancel.
        void Ask(std::vector<UnsavedDocument> documents, std::function<void()> action);

        void Draw();

    private:
        // Saves the documents in order and stops at the first failure
        bool SaveAll();

        bool m_openRequested = false;
        std::vector<UnsavedDocument> m_documents;
        std::function<void()> m_action;

        // Label of the document that could not be saved, empty if there is none
        std::string m_failedLabel;

        SceneNameField m_sceneNameField;
};
