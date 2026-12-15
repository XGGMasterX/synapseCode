#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>

namespace synapse::core::project {

struct WorkspaceConfig {
    std::string locale{"en"};
    std::string activeTarget;
    std::string buildType{"Debug"};
    std::string buildDirectory{"build"};
    int tabSize{4};
    std::string agentCliCommand;
    nlohmann::json custom = nlohmann::json::object();

    nlohmann::json toJson() const;
    static WorkspaceConfig fromJson(const nlohmann::json& json);

    std::optional<nlohmann::json> getValue(const std::string& key) const;
    bool setValue(const std::string& key, const nlohmann::json& value);
};

}
