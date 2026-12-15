#pragma once

#include "synapse/core/events/IEventBus.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/theme/IThemeService.hpp"

#include <map>
#include <unordered_map>

namespace synapse::core::theme {

class JsonThemeService final : public IThemeService {
public:
    JsonThemeService(
        const filesystem::IFileSystem& fileSystem,
        events::IEventBus* eventBus = nullptr);

    bool loadThemesDirectory(const std::filesystem::path& directory) override;
    bool loadWorkspaceOverrides(const std::filesystem::path& workspaceRoot) override;
    bool setTheme(const std::string& themeId) override;
    bool setColorOverride(const std::string& tokenKey, const std::string& hexColor) override;
    void resetOverrides() override;

    std::string activeThemeId() const override;
    ThemeDefinition activeTheme() const override;
    std::vector<ThemeInfo> availableThemes() const override;

private:
    static ThemeDefinition makeDefaultTheme();
    void saveOverrides() const;
    void publishChanged();

    const filesystem::IFileSystem& fileSystem_;
    events::IEventBus* eventBus_{nullptr};
    std::unordered_map<std::string, ThemeDefinition> themes_;
    std::string activeThemeId_{"carbon-dark"};
    std::filesystem::path overridesFilePath_;
    std::map<std::string, ColorRgba> overrides_;
};

}
