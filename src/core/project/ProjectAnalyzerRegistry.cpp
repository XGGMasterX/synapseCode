#include "synapse/core/project/ProjectAnalyzerRegistry.hpp"

#include <algorithm>

namespace synapse::core::project {

namespace {

void mergeStrings(std::vector<std::string>& dst, const std::vector<std::string>& src) {
    for (const auto& item : src) {
        if (std::find(dst.begin(), dst.end(), item) == dst.end()) {
            dst.push_back(item);
        }
    }
}

}

void ProjectAnalyzerRegistry::registerAnalyzer(std::unique_ptr<IProjectAnalyzer> analyzer) {
    if (analyzer) {
        analyzers_.push_back(std::move(analyzer));
    }
}

ProjectMetadata ProjectAnalyzerRegistry::analyzeWorkspace(const std::filesystem::path& rootPath) const {
    ProjectMetadata combined;
    combined.rootPath = rootPath;
    combined.projectName = rootPath.filename().string();
    if (combined.projectName.empty()) {
        combined.projectName = rootPath.string();
    }

    std::size_t matchedCount = 0;
    for (const auto& analyzer : analyzers_) {
        if (!analyzer->canAnalyze(rootPath)) {
            continue;
        }
        const ProjectMetadata partial = analyzer->analyze(rootPath);
        if (matchedCount == 0) {
            combined = partial;
        } else {
            if (combined.buildSystem != partial.buildSystem) {
                combined.buildSystem = BuildSystem::Mixed;
            }
            if (combined.ecosystem != partial.ecosystem) {
                combined.ecosystem = ProjectEcosystem::Mixed;
            }
            if (combined.version.empty()) {
                combined.version = partial.version;
            }
            if (combined.languageStandard.empty()) {
                combined.languageStandard = partial.languageStandard;
            } else if (!partial.languageStandard.empty() &&
                       combined.languageStandard != partial.languageStandard) {
                combined.languageStandard += " / " + partial.languageStandard;
            }
            mergeStrings(combined.buildFiles, partial.buildFiles);
            mergeStrings(combined.sourceRoots, partial.sourceRoots);
            mergeStrings(combined.modules, partial.modules);
            mergeStrings(combined.presets, partial.presets);
            for (const auto& t : partial.targets) {
                combined.targets.push_back(t);
            }
            for (const auto& d : partial.dependencies) {
                combined.dependencies.push_back(d);
            }
        }
        ++matchedCount;
    }

    return combined;
}

}
