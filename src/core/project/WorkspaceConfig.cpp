#include "synapse/core/project/WorkspaceConfig.hpp"

#include <algorithm>

namespace synapse::core::project {

nlohmann::json WorkspaceConfig::toJson() const {
    return nlohmann::json{
        {"locale", locale},
        {"activeTarget", activeTarget},
        {"buildType", buildType},
        {"buildDirectory", buildDirectory},
        {"tabSize", tabSize},
        {"agentCliCommand", agentCliCommand},
        {"custom", custom.is_object() ? custom : nlohmann::json::object()},
    };
}

WorkspaceConfig WorkspaceConfig::fromJson(const nlohmann::json& json) {
    WorkspaceConfig cfg;
    if (!json.is_object()) {
        return cfg;
    }
    if (json.contains("locale") && json["locale"].is_string()) {
        cfg.locale = json["locale"].get<std::string>();
    }
    if (json.contains("activeTarget") && json["activeTarget"].is_string()) {
        cfg.activeTarget = json["activeTarget"].get<std::string>();
    }
    if (json.contains("buildType") && json["buildType"].is_string()) {
        cfg.buildType = json["buildType"].get<std::string>();
    }
    if (json.contains("buildDirectory") && json["buildDirectory"].is_string()) {
        cfg.buildDirectory = json["buildDirectory"].get<std::string>();
    }
    if (json.contains("tabSize") && json["tabSize"].is_number_integer()) {
        cfg.tabSize = std::clamp(json["tabSize"].get<int>(), 2, 8);
    }
    if (json.contains("agentCliCommand") && json["agentCliCommand"].is_string()) {
        cfg.agentCliCommand = json["agentCliCommand"].get<std::string>();
    }
    if (json.contains("custom") && json["custom"].is_object()) {
        cfg.custom = json["custom"];
    }
    return cfg;
}

std::optional<nlohmann::json> WorkspaceConfig::getValue(const std::string& key) const {
    if (key == "locale") {
        return nlohmann::json(locale);
    }
    if (key == "activeTarget") {
        return nlohmann::json(activeTarget);
    }
    if (key == "buildType") {
        return nlohmann::json(buildType);
    }
    if (key == "buildDirectory") {
        return nlohmann::json(buildDirectory);
    }
    if (key == "tabSize") {
        return nlohmann::json(tabSize);
    }
    if (key == "agentCliCommand") {
        return nlohmann::json(agentCliCommand);
    }
    if (key.rfind("custom.", 0) == 0 && custom.is_object()) {
        const std::string subKey = key.substr(7);
        if (custom.contains(subKey)) {
            return custom[subKey];
        }
    }
    return std::nullopt;
}

bool WorkspaceConfig::setValue(const std::string& key, const nlohmann::json& value) {
    if (key == "locale" && value.is_string()) {
        locale = value.get<std::string>();
        return true;
    }
    if (key == "activeTarget" && value.is_string()) {
        activeTarget = value.get<std::string>();
        return true;
    }
    if (key == "buildType" && value.is_string()) {
        buildType = value.get<std::string>();
        return true;
    }
    if (key == "buildDirectory" && value.is_string()) {
        buildDirectory = value.get<std::string>();
        return true;
    }
    if (key == "tabSize") {
        if (value.is_number_integer()) {
            tabSize = std::clamp(value.get<int>(), 2, 8);
            return true;
        }
        if (value.is_string()) {
            try {
                tabSize = std::clamp(std::stoi(value.get<std::string>()), 2, 8);
                return true;
            } catch (...) {
                return false;
            }
        }
        return false;
    }
    if (key == "agentCliCommand" && value.is_string()) {
        agentCliCommand = value.get<std::string>();
        return true;
    }
    if (key.rfind("custom.", 0) == 0) {
        const std::string subKey = key.substr(7);
        if (subKey.empty()) {
            return false;
        }
        if (!custom.is_object()) {
            custom = nlohmann::json::object();
        }
        custom[subKey] = value;
        return true;
    }
    return false;
}

}
