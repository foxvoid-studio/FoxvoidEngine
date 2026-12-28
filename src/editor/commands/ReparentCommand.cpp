#include "ReparentCommand.hpp"

ReparentCommand::ReparentCommand(GameObject* object, GameObject* newParent)
    : m_object(object), m_newParent(newParent),
      m_oldParent(object->GetParent()), m_oldChildIndex(object->GetChildIndex())
{
}

void ReparentCommand::Execute() {
    m_object->SetParent(m_newParent);
}

void ReparentCommand::Undo() {
    m_object->SetParentAt(m_oldParent, m_oldChildIndex);
}
