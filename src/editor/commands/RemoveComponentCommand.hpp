#pragma once

#include <cstddef>
#include <memory>
#include "ICommand.hpp"
#include "scene/GameObject.hpp"

// Removes a component from its GameObject, and keeps it in memory for undo.
class RemoveComponentCommand : public ICommand {
    public:
        RemoveComponentCommand(GameObject* object, Component* component);

        void Execute() override;
        void Undo() override;

    private:
        GameObject* m_object;
        Component* m_component;

        // Position in the component list: it decides the update and render order
        size_t m_index = 0;

        // Holds the component while it is removed. Older commands point to it,
        // so it must stay alive as long as they can be undone.
        std::unique_ptr<Component> m_savedComponent;
};
