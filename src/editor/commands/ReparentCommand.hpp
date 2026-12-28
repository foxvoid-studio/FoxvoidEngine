#pragma once

#include <cstddef>
#include "ICommand.hpp"
#include "scene/GameObject.hpp"

// Moves a GameObject under another parent, or to the root of the scene.
class ReparentCommand : public ICommand {
    public:
        // A null parent moves the object to the root
        ReparentCommand(GameObject* object, GameObject* newParent);

        void Execute() override;
        void Undo() override;

    private:
        GameObject* m_object;
        GameObject* m_newParent;

        // Where the object was attached before the move
        GameObject* m_oldParent;
        size_t m_oldChildIndex;
};
