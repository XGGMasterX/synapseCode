#pragma once

#include "synapse/core/editor/Document.hpp"
#include "synapse/core/editor/ICommand.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace synapse::core::editor {

class ReplaceContentCommand final : public ICommand {
public:
    ReplaceContentCommand(
        Document& document,
        std::string previousContent,
        std::string nextContent,
        std::string label = "edit");

    void execute() override;
    void undo() override;
    std::string description() const override;

private:
    Document& document_;
    std::string previousContent_;
    std::string nextContent_;
    std::string label_;
};

class CommandHistory {
public:
    explicit CommandHistory(std::size_t maxEntries = 200);

    void execute(std::unique_ptr<ICommand> command);
    bool undo();
    bool redo();
    void clear();

    bool canUndo() const noexcept;
    bool canRedo() const noexcept;
    std::size_t undoSize() const noexcept;
    std::size_t redoSize() const noexcept;

private:
    std::size_t maxEntries_;
    std::vector<std::unique_ptr<ICommand>> undoStack_;
    std::vector<std::unique_ptr<ICommand>> redoStack_;
};

}
