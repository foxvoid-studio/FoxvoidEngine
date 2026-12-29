#include "UnsavedChangesDialog.hpp"
#include <algorithm>
#include <utility>
#include <imgui.h>
#include <extras/IconsFontAwesome6.h>

void UnsavedChangesDialog::Ask(std::vector<UnsavedDocument> documents, std::function<void()> action) {
    if (documents.empty()) {
        action();
        return;
    }

    m_documents = std::move(documents);
    m_action = std::move(action);
    m_failedLabel.clear();
    m_openRequested = true;
}

bool UnsavedChangesDialog::SaveAll() {
    while (!m_documents.empty()) {
        const UnsavedDocument& document = m_documents.front();
        const std::string path = document.needsSceneName ? m_sceneNameField.GetPath() : "";

        if (!document.save(path)) {
            m_failedLabel = document.label;
            return false;
        }
        m_documents.erase(m_documents.begin());
    }
    return true;
}

void UnsavedChangesDialog::Draw() {
    if (m_openRequested) {
        // Replaces any other modal that is open
        ImGui::OpenPopup("Unsaved Changes");
        m_openRequested = false;
    }

    bool runAction = false;

    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Unsaved Changes", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("These changes are not saved:");
        for (const auto& document : m_documents) {
            ImGui::BulletText("%s", document.label.c_str());
        }
        ImGui::Spacing();

        const bool needsSceneName = std::any_of(m_documents.begin(), m_documents.end(),
            [](const UnsavedDocument& document) { return document.needsSceneName; });
        if (needsSceneName) m_sceneNameField.Draw();

        if (!m_failedLabel.empty()) {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), ICON_FA_TRIANGLE_EXCLAMATION " Could not save %s. See the console.", m_failedLabel.c_str());
        }

        ImGui::Separator();
        ImGui::Spacing();

        const bool overwrites = needsSceneName && m_sceneNameField.FileExists();
        ImGui::BeginDisabled(needsSceneName && !m_sceneNameField.IsValid());
        if (ImGui::Button(overwrites ? "Overwrite###Save" : "Save###Save", ImVec2(140, 0))) {
            runAction = SaveAll();
        }
        ImGui::EndDisabled();

        ImGui::SameLine();
        if (ImGui::Button("Don't Save", ImVec2(140, 0))) {
            runAction = true;
        }

        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(140, 0))) {
            m_documents.clear();
            m_action = nullptr;
            ImGui::CloseCurrentPopup();
        }

        if (runAction) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    if (runAction) {
        m_documents.clear();
        // Moved first: the action may ask another question
        auto action = std::move(m_action);
        m_action = nullptr;
        action();
    }
}
