#include "synapse/core/theme/JsonThemeService.hpp"
#include "synapse/core/events/Events.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>

namespace synapse::core::theme {

namespace {

void flattenColors(
    const nlohmann::json& node,
    const std::string& prefix,
    std::map<std::string, ColorRgba>& out) {
    if (!node.is_object()) {
        return;
    }
    for (auto it = node.begin(); it != node.end(); ++it) {
        const std::string key = prefix.empty() ? it.key() : prefix + "." + it.key();
        if (it.value().is_object()) {
            flattenColors(it.value(), key, out);
        } else if (it.value().is_string()) {
            if (const auto parsed = ColorRgba::fromHex(it.value().get<std::string>()); parsed.has_value()) {
                out[key] = *parsed;
            }
        }
    }
}

}

JsonThemeService::JsonThemeService(
    const filesystem::IFileSystem& fileSystem,
    events::IEventBus* eventBus)
    : fileSystem_(fileSystem), eventBus_(eventBus) {
    auto def = makeDefaultTheme();
    themes_[def.info.id] = std::move(def);
}

ThemeDefinition JsonThemeService::makeDefaultTheme() {
    ThemeDefinition def;
    def.info = ThemeInfo{"carbon-dark", "Carbon Dark", "dark"};
    const std::pair<const char*, const char*> defaults[] = {
        {"ui.canvasBg", "#121214"},
        {"ui.boxBg", "#1A1A1D"},
        {"ui.headerBg", "#202024"},
        {"ui.elevatedBg", "#27272C"},
        {"ui.hoverBg", "#2D2D33"},
        {"ui.activeBg", "#32353C"},
        {"ui.inputBg", "#151518"},
        {"ui.borderSubtle", "#2D2D33"},
        {"ui.borderStrong", "#404049"},
        {"ui.accent", "#5882B5"},
        {"ui.textPrimary", "#D5D7DC"},
        {"ui.textSecondary", "#999DA7"},
        {"ui.textMuted", "#6D717C"},
        {"editor.lineHighlight", "#222327"},
        {"editor.selection", "#36475DA6"},
        {"editor.diffRemovedBg", "#C7586229"},
        {"editor.diffRemovedKeepBg", "#C7586212"},
        {"editor.diffAddedBg", "#5DA37129"},
        {"editor.diffStruckBg", "#252529B3"},
        {"status.ok", "#639E7A"},
        {"status.warn", "#C79A52"},
        {"status.error", "#C4636B"},
        {"status.agentPending", "#A082CF"},
        {"status.gitCreated", "#68A377"},
        {"status.gitModified", "#CF935A"},
        {"status.gitDeleted", "#C7676F"},
        {"syntax.keyword", "#7CA7D9"},
        {"syntax.type", "#67B0A5"},
        {"syntax.string", "#C2977C"},
        {"syntax.number", "#9EB896"},
        {"syntax.comment", "#6A707A"},
        {"syntax.preprocessor", "#A88AC0"},
        {"syntax.function", "#D1C798"},
    };
    for (const auto& [k, v] : defaults) {
        if (const auto c = ColorRgba::fromHex(v); c.has_value()) {
            def.colors[k] = *c;
        }
    }
    return def;
}

bool JsonThemeService::loadThemesDirectory(const std::filesystem::path& directory) {
    if (!fileSystem_.isDirectory(directory)) {
        return false;
    }

    const auto tree = fileSystem_.listTree(directory, 1);
    bool loadedAny = false;
    for (const auto& entry : tree.children) {
        if (entry.isDirectory || entry.path.extension() != ".json") {
            continue;
        }
        const auto raw = fileSystem_.readText(entry.path);
        if (!raw.has_value()) {
            continue;
        }
        try {
            const auto parsed = nlohmann::json::parse(*raw);
            if (!parsed.is_object()) {
                continue;
            }
            ThemeDefinition def = makeDefaultTheme();
            def.info.id = parsed.value("id", entry.path.stem().string());
            def.info.name = parsed.value("name", def.info.id);
            def.info.variant = parsed.value("variant", "dark");
            if (parsed.contains("colors") && parsed["colors"].is_object()) {
                flattenColors(parsed["colors"], "", def.colors);
            }
            themes_[def.info.id] = std::move(def);
            loadedAny = true;
        } catch (const nlohmann::json::exception&) {
        }
    }
    return loadedAny;
}

bool JsonThemeService::loadWorkspaceOverrides(const std::filesystem::path& workspaceRoot) {
    overrides_.clear();
    if (workspaceRoot.empty()) {
        overridesFilePath_.clear();
        return false;
    }
    overridesFilePath_ = workspaceRoot / ".synapsecode" / "theme-overrides.json";
    const auto raw = fileSystem_.readText(overridesFilePath_);
    if (!raw.has_value()) {
        return false;
    }
    try {
        const auto parsed = nlohmann::json::parse(*raw);
        if (parsed.is_object()) {
            flattenColors(parsed, "", overrides_);
            publishChanged();
            return true;
        }
    } catch (const nlohmann::json::exception&) {
    }
    return false;
}

void JsonThemeService::saveOverrides() const {
    if (overridesFilePath_.empty()) {
        return;
    }
    nlohmann::json out = nlohmann::json::object();
    for (const auto& [key, val] : overrides_) {
        out[key] = val.toHex();
    }
    fileSystem_.writeText(overridesFilePath_, out.dump(2) + "\n");
}

void JsonThemeService::publishChanged() {
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::ThemeChangedEvent{activeThemeId_});
    }
}

bool JsonThemeService::setTheme(const std::string& themeId) {
    if (!themes_.contains(themeId)) {
        return false;
    }
    activeThemeId_ = themeId;
    publishChanged();
    return true;
}

bool JsonThemeService::setColorOverride(const std::string& tokenKey, const std::string& hexColor) {
    const auto parsed = ColorRgba::fromHex(hexColor);
    if (!parsed.has_value() || tokenKey.empty()) {
        return false;
    }
    overrides_[tokenKey] = *parsed;
    saveOverrides();
    publishChanged();
    return true;
}

void JsonThemeService::resetOverrides() {
    overrides_.clear();
    saveOverrides();
    publishChanged();
}

std::string JsonThemeService::activeThemeId() const {
    return activeThemeId_;
}

ThemeDefinition JsonThemeService::activeTheme() const {
    ThemeDefinition result = themes_.contains(activeThemeId_)
                                 ? themes_.at(activeThemeId_)
                                 : makeDefaultTheme();
    for (const auto& [key, val] : overrides_) {
        result.colors[key] = val;
    }
    return result;
}

std::vector<ThemeInfo> JsonThemeService::availableThemes() const {
    std::vector<ThemeInfo> list;
    list.reserve(themes_.size());
    for (const auto& [id, def] : themes_) {
        list.push_back(def.info);
    }
    std::sort(list.begin(), list.end(),
              [](const ThemeInfo& a, const ThemeInfo& b) { return a.id < b.id; });
    return list;
}

}
