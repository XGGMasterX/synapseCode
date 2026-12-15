#pragma once

#include "synapse/core/theme/ThemeDefinition.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace synapse::core::theme {

class IThemeService {
public:
    virtual ~IThemeService() = default;

    virtual bool loadThemesDirectory(const std::filesystem::path& directory) = 0;
    virtual bool loadWorkspaceOverrides(const std::filesystem::path& workspaceRoot) = 0;
    virtual bool setTheme(const std::string& themeId) = 0;
    virtual bool setColorOverride(const std::string& tokenKey, const std::string& hexColor) = 0;
    virtual void resetOverrides() = 0;

    virtual std::string activeThemeId() const = 0;
    virtual ThemeDefinition activeTheme() const = 0;
    virtual std::vector<ThemeInfo> availableThemes() const = 0;
};

}
