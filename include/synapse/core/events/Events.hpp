#pragma once

#include <filesystem>
#include <string>

namespace synapse::core::events {

struct LocaleChangedEvent {
    std::string localeCode;
};

struct WorkspaceLoadedEvent {
    std::filesystem::path rootPath;
    std::string projectName;
};

struct DocumentOpenedEvent {
    std::filesystem::path path;
};

struct DocumentSavedEvent {
    std::filesystem::path path;
};

struct DocumentModifiedEvent {
    std::filesystem::path path;
    bool dirty{true};
};

struct ConfigUpdatedEvent {
    std::string key;
    std::string value;
};

struct AgentToolExecutedEvent {
    std::string toolName;
    bool success{false};
    std::string summary;
};

struct AgentReviewChangedEvent {
    std::filesystem::path path;
    bool hasPending{false};
};

struct GitStatusUpdatedEvent {
    std::string branch;
    std::size_t changedFiles{0};
};

struct BuildStartedEvent {
    std::string action;
    std::string commandLine;
};

struct BuildFinishedEvent {
    std::string action;
    int exitCode{0};
    bool cancelled{false};
};

struct ThemeChangedEvent {
    std::string themeId;
};

}
