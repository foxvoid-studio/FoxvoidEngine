#pragma once

#include "ICommand.hpp"
#include <memory>
#include <vector>

// Undo and redo stacks, limited to 50 commands. Cleared with the Scene, disabled during Play.
class CommandHistory {
    public:
        // Executes a new command, and records it if the history is enabled
        static void AddCommand(std::unique_ptr<ICommand> command);

        // Disabling clears the history. The commands hold raw pointers to the objects of the scene,
        // and scripts can destroy these objects at any time during Play.
        static void SetEnabled(bool enabled);

        static void Undo();
        static void Redo();
        static void Clear();

        static bool CanUndo();
        static bool CanRedo();

    private:
        static std::vector<std::unique_ptr<ICommand>> m_undoStack;
        static std::vector<std::unique_ptr<ICommand>> m_redoStack;

        static bool s_isEnabled;

        // List to avoid infinite memory usage
        static const size_t MAX_HISTORY = 50;
};
