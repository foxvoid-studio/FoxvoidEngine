#pragma once

#include "ICommand.hpp"
#include "scene/Scene.hpp"
#include "scene/GameObject.hpp"

// Creates a GameObject, with its descendants if it comes from a prefab.
class CreateObjectCommand : public ICommand {
    public:
        CreateObjectCommand(Scene& scene, GameObject* newObject);

        void Execute() override;
        void Undo() override;

    private:
        Scene& m_scene;
        GameObject* m_targetObject;

        // Holds the objects while the creation is undone
        ExtractedHierarchy m_savedHierarchy;

        bool m_isFirstExecution;
};
