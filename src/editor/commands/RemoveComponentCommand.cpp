#include "RemoveComponentCommand.hpp"
#include <utility>

RemoveComponentCommand::RemoveComponentCommand(GameObject* object, Component* component)
    : m_object(object), m_component(component)
{
}

void RemoveComponentCommand::Execute() {
    if (!m_object) return;

    m_savedComponent = m_object->ExtractComponent(m_component, m_index);
}

void RemoveComponentCommand::Undo() {
    if (!m_object) return;

    // m_component stays valid: the GameObject owns the same instance again
    m_object->InsertComponent(std::move(m_savedComponent), m_index);
}
