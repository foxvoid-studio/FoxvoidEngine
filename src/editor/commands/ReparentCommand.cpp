#include "ReparentCommand.hpp"
#include <utility>

ReparentCommand::ReparentCommand(Scene& scene, GameObject* object, GameObject* newParent, bool persistent)
    : m_scene(scene), m_object(object), m_newParent(newParent),
      m_oldPersistent(object->IsPersistentInHierarchy()),
      m_newPersistent(newParent ? newParent->IsPersistentInHierarchy() : persistent),
      m_oldParent(object->GetParent()), m_oldChildIndex(object->GetChildIndex())
{
}

void ReparentCommand::Execute() {
    if (m_oldPersistent == m_newPersistent) {
        m_object->SetParent(m_newParent);
        return;
    }

    ExtractedHierarchy hierarchy = m_scene.ExtractHierarchy(m_object);

    m_oldStates.clear();
    for (const ExtractedHierarchy::Entry& entry : hierarchy.entries) {
        m_oldStates.push_back({ entry.sceneIndex, entry.object->id });
    }

    m_scene.AppendHierarchy(std::move(hierarchy), m_newParent, m_newPersistent);
}

void ReparentCommand::Undo() {
    if (m_oldPersistent == m_newPersistent) {
        m_object->SetParentAt(m_oldParent, m_oldChildIndex);
        return;
    }

    // The later commands are already undone: these are the same objects, in the same order
    ExtractedHierarchy hierarchy = m_scene.ExtractHierarchy(m_object);

    for (size_t i = 0; i < hierarchy.entries.size() && i < m_oldStates.size(); ++i) {
        ExtractedHierarchy::Entry& entry = hierarchy.entries[i];
        entry.sceneIndex = m_oldStates[i].sceneIndex;
        entry.object->id = m_oldStates[i].id;
        entry.object->isPersistent = m_oldPersistent;
    }
    hierarchy.parent = m_oldParent;
    hierarchy.childIndex = m_oldChildIndex;

    m_scene.InjectHierarchy(std::move(hierarchy));
}
