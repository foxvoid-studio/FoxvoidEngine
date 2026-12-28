#include "DeleteObjectCommand.hpp"
#include <utility>

DeleteObjectCommand::DeleteObjectCommand(Scene& scene, GameObject* object)
    : m_scene(scene), m_targetObject(object)
{}

void DeleteObjectCommand::Execute() {
    // Redo or initial execution
    // Remove the object and its descendants from the scene and store them safely in this command
    m_savedHierarchy = m_scene.ExtractHierarchy(m_targetObject);
}

void DeleteObjectCommand::Undo() {
    // Give the objects back to the scene. They are the same instances,
    // so m_targetObject and the pointers of the other commands stay valid.
    m_scene.InjectHierarchy(std::move(m_savedHierarchy));
}
