#include "CreateObjectCommand.hpp"
#include <utility>

CreateObjectCommand::CreateObjectCommand(Scene& scene, GameObject* newObject)
    : m_scene(scene), m_targetObject(newObject), m_isFirstExecution(true)
{
}

void CreateObjectCommand::Execute() {
    if (m_isFirstExecution) {
        // The object was already created by the UI before calling this command.
        // We do nothing on the very first execution.
        m_isFirstExecution = false;
    }
    else {
        // Redo: Put the objects back into the scene
        m_scene.InjectHierarchy(std::move(m_savedHierarchy));
    }
}

void CreateObjectCommand::Undo() {
    // Undo: Remove the object and its descendants from the scene and hold them here
    m_savedHierarchy = m_scene.ExtractHierarchy(m_targetObject);
}
