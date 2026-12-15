#pragma once

#include <string>

namespace synapse::core::editor {

class ICommand {
public:
    virtual ~ICommand() = default;

    virtual void execute() = 0;
    virtual void undo() = 0;
    virtual std::string description() const = 0;
};

}
