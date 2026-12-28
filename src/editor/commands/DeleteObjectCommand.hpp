#pragma once

#include "ICommand.hpp"
#include "scene/Scene.hpp"
#include "scene/GameObject.hpp"

// Deletes a GameObject with its descendants, and keeps them in memory for undo.
class DeleteObjectCommand : public ICommand {
    public:
        DeleteObjectCommand(Scene& scene, GameObject* object);

        void Execute() override;
        void Undo() override;

    private:
        Scene& m_scene;
        GameObject* m_targetObject;

        // Holds the objects while they are "deleted". Older commands point to them,
        // so they must stay alive as long as these commands can be undone.
        ExtractedHierarchy m_savedHierarchy;
};
