#include "synapse/core/project/WorkspaceConfig.hpp"

#include <algorithm>

namespace synapse::core::project {

nlohmann::json WorkspaceConfig::toJson() const {
    return nlohmann::json{
        {"locale", locale},
        {"theme", theme},
        {"projectRoot", projectRoot},
        {"activeTarget", activeTarget},
        {"buildType", buildType},
        {"buildDirectory", buildDirectory},
        {"executableName", executableName},
        {"executablePath", executablePath},
        {"runWorkingDir", runWorkingDir},
        {"configureArgs", configureArgs},
        {"compiler", compiler},
        {"generator", generator},
        {"cmakePreset", cmakePreset},
        {"jdkPath", jdkPath},
        {"maxParallelJobs", maxParallelJobs},
        {"runArgs", runArgs},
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
    if (json.contains("theme") && json["theme"].is_string()) {
        cfg.theme = json["theme"].get<std::string>();
    }
    if (json.contains("projectRoot") && json["projectRoot"].is_string()) {
        cfg.projectRoot = json["projectRoot"].get<std::string>();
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
    if (json.contains("executableName") && json["executableName"].is_string()) {
        cfg.executableName = json["executableName"].get<std::string>();
    }
    if (json.contains("executablePath") && json["executablePath"].is_string()) {
        cfg.executablePath = json["executablePath"].get<std::string>();
    }
    if (json.contains("runWorkingDir") && json["runWorkingDir"].is_string()) {
        cfg.runWorkingDir = json["runWorkingDir"].get<std::string>();
    }
    if (json.contains("configureArgs") && json["configureArgs"].is_string()) {
        cfg.configureArgs = json["configureArgs"].get<std::string>();
    }
    if (json.contains("compiler") && json["compiler"].is_string()) {
        cfg.compiler = json["compiler"].get<std::string>();
    }
    if (json.contains("generator") && json["generator"].is_string()) {
        cfg.generator = json["generator"].get<std::string>();
    }
    if (json.contains("cmakePreset") && json["cmakePreset"].is_string()) {
        cfg.cmakePreset = json["cmakePreset"].get<std::string>();
    }
    if (json.contains("jdkPath") && json["jdkPath"].is_string()) {
        cfg.jdkPath = json["jdkPath"].get<std::string>();
    }
    if (json.contains("maxParallelJobs") && json["maxParallelJobs"].is_number_integer()) {
        cfg.maxParallelJobs = std::clamp(json["maxParallelJobs"].get<int>(), 1, 32);
    }
    if (json.contains("runArgs") && json["runArgs"].is_string()) {
        cfg.runArgs = json["runArgs"].get<std::string>();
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
    if (key == "theme") {
        return nlohmann::json(theme);
    }
    if (key == "projectRoot") {
        return nlohmann::json(projectRoot);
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
    if (key == "executableName") {
        return nlohmann::json(executableName);
    }
    if (key == "executablePath") {
        return nlohmann::json(executablePath);
    }
    if (key == "runWorkingDir") {
        return nlohmann::json(runWorkingDir);
    }
    if (key == "configureArgs") {
        return nlohmann::json(configureArgs);
    }
    if (key == "compiler") {
        return nlohmann::json(compiler);
    }
    if (key == "generator") {
        return nlohmann::json(generator);
    }
    if (key == "cmakePreset") {
        return nlohmann::json(cmakePreset);
    }
    if (key == "jdkPath") {
        return nlohmann::json(jdkPath);
    }
    if (key == "maxParallelJobs") {
        return nlohmann::json(maxParallelJobs);
    }
    if (key == "runArgs") {
        return nlohmann::json(runArgs);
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
    if (key == "theme" && value.is_string()) {
        theme = value.get<std::string>();
        return true;
    }
    if (key == "projectRoot" && value.is_string()) {
        projectRoot = value.get<std::string>();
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
    if (key == "executableName" && value.is_string()) {
        executableName = value.get<std::string>();
        return true;
    }
    if (key == "executablePath" && value.is_string()) {
        executablePath = value.get<std::string>();
        return true;
    }
    if (key == "runWorkingDir" && value.is_string()) {
        runWorkingDir = value.get<std::string>();
        return true;
    }
    if (key == "configureArgs" && value.is_string()) {
        configureArgs = value.get<std::string>();
        return true;
    }
    if (key == "compiler" && value.is_string()) {
        compiler = value.get<std::string>();
        return true;
    }
    if (key == "generator" && value.is_string()) {
        generator = value.get<std::string>();
        return true;
    }
    if (key == "cmakePreset" && value.is_string()) {
        cmakePreset = value.get<std::string>();
        return true;
    }
    if (key == "jdkPath" && value.is_string()) {
        jdkPath = value.get<std::string>();
        return true;
    }
    if (key == "maxParallelJobs") {
        if (value.is_number_integer()) {
            maxParallelJobs = std::clamp(value.get<int>(), 1, 32);
            return true;
        }
        if (value.is_string()) {
            try {
                maxParallelJobs = std::clamp(std::stoi(value.get<std::string>()), 1, 32);
                return true;
            } catch (...) {
                return false;
            }
        }
        return false;
    }
    if (key == "runArgs" && value.is_string()) {
        runArgs = value.get<std::string>();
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
