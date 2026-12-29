#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include "ICommand.hpp"
#include "scene/Scene.hpp"
#include "scene/GameObject.hpp"

// Moves a GameObject under another parent, or to the root of the open scene or of the persistent scene.
class ReparentCommand : public ICommand {
    public:
        // A null parent moves the object to the root of the scene chosen by persistent.
        // Otherwise, the object joins the scene of its parent and persistent is ignored.
        ReparentCommand(Scene& scene, GameObject* object, GameObject* newParent, bool persistent);

        void Execute() override;
        void Undo() override;

    private:
        // What changes for each moved object when it goes to the other scene
        struct OldState {
            size_t sceneIndex;
            uint64_t id;
        };

        Scene& m_scene;
        GameObject* m_object;
        GameObject* m_newParent;

        bool m_oldPersistent;
        bool m_newPersistent;

        // Where the object was attached before the move
        GameObject* m_oldParent;
        size_t m_oldChildIndex;

        // The object and its descendants, in the order of the scene.
        // Empty if the object stays in the same scene.
        std::vector<OldState> m_oldStates;
};
