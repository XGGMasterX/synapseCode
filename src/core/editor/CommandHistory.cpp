#include "synapse/core/editor/CommandHistory.hpp"

namespace synapse::core::editor {

ReplaceContentCommand::ReplaceContentCommand(
    Document& document,
    std::string previousContent,
    std::string nextContent,
    std::string label)
    : document_(document),
      previousContent_(std::move(previousContent)),
      nextContent_(std::move(nextContent)),
      label_(std::move(label)) {}

void ReplaceContentCommand::execute() {
    document_.setContent(nextContent_, true);
}

void ReplaceContentCommand::undo() {
    document_.setContent(previousContent_, true);
}

std::string ReplaceContentCommand::description() const {
    return label_;
}

CommandHistory::CommandHistory(std::size_t maxEntries)
    : maxEntries_(maxEntries == 0 ? 1 : maxEntries) {}

void CommandHistory::execute(std::unique_ptr<ICommand> command) {
    if (!command) {
        return;
    }
    command->execute();
    undoStack_.push_back(std::move(command));
    if (undoStack_.size() > maxEntries_) {
        undoStack_.erase(undoStack_.begin());
    }
    redoStack_.clear();
}

bool CommandHistory::undo() {
    if (undoStack_.empty()) {
        return false;
    }
    auto command = std::move(undoStack_.back());
    undoStack_.pop_back();
    command->undo();
    redoStack_.push_back(std::move(command));
    return true;
}

bool CommandHistory::redo() {
    if (redoStack_.empty()) {
        return false;
    }
    auto command = std::move(redoStack_.back());
    redoStack_.pop_back();
    command->execute();
    undoStack_.push_back(std::move(command));
    return true;
}

void CommandHistory::clear() {
    undoStack_.clear();
    redoStack_.clear();
}

bool CommandHistory::canUndo() const noexcept {
    return !undoStack_.empty();
}

bool CommandHistory::canRedo() const noexcept {
    return !redoStack_.empty();
}

std::size_t CommandHistory::undoSize() const noexcept {
    return undoStack_.size();
}

std::size_t CommandHistory::redoSize() const noexcept {
    return redoStack_.size();
}

}
