#pragma once

#include "synapse/core/project/ProjectMetadata.hpp"

#include <filesystem>
#include <string>

namespace synapse::core::project {

class IProjectAnalyzer {
public:
    virtual ~IProjectAnalyzer() = default;

    virtual std::string name() const = 0;
    virtual bool canAnalyze(const std::filesystem::path& rootPath) const = 0;
    virtual ProjectMetadata analyze(const std::filesystem::path& rootPath) const = 0;
};

}
