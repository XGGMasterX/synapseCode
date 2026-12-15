#pragma once

#include "synapse/core/project/IProjectAnalyzer.hpp"

#include <memory>
#include <vector>

namespace synapse::core::project {

class ProjectAnalyzerRegistry {
public:
    void registerAnalyzer(std::unique_ptr<IProjectAnalyzer> analyzer);
    ProjectMetadata analyzeWorkspace(const std::filesystem::path& rootPath) const;

private:
    std::vector<std::unique_ptr<IProjectAnalyzer>> analyzers_;
};

}
