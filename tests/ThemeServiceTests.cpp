#include "synapse/core/events/EventBus.hpp"
#include "synapse/core/events/Events.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/theme/JsonThemeService.hpp"

#include <filesystem>
#include <gtest/gtest.h>

namespace {

TEST(ThemeServiceTests, LoadsThemesAndPersistsColorOverrides) {
    const auto tempDir = std::filesystem::temp_directory_path() / "synapse_theme_test";
    std::filesystem::remove_all(tempDir);
    std::filesystem::create_directories(tempDir);

    synapse::core::events::EventBus bus;
    synapse::core::filesystem::LocalFileSystem fs;
    synapse::core::theme::JsonThemeService themes(fs, &bus);

    const auto themesDir = std::filesystem::path(SYNAPSE_SOURCE_DIR) / "resources" / "themes";
    ASSERT_TRUE(themes.loadThemesDirectory(themesDir));
    EXPECT_GE(themes.availableThemes().size(), 3U);

    std::string changedTheme;
    bus.subscribe<synapse::core::events::ThemeChangedEvent>(
        [&](const synapse::core::events::ThemeChangedEvent& ev) {
            changedTheme = ev.themeId;
        });

    ASSERT_TRUE(themes.setTheme("paper-light"));
    EXPECT_EQ(changedTheme, "paper-light");
    EXPECT_EQ(themes.activeTheme().info.variant, "light");

    themes.loadWorkspaceOverrides(tempDir);
    ASSERT_TRUE(themes.setColorOverride("ui.accent", "#667788"));
    EXPECT_EQ(themes.activeTheme().color("ui.accent").toHex(), "#667788");

    synapse::core::theme::JsonThemeService reloaded(fs);
    ASSERT_TRUE(reloaded.loadThemesDirectory(themesDir));
    ASSERT_TRUE(reloaded.loadWorkspaceOverrides(tempDir));
    EXPECT_EQ(reloaded.activeTheme().color("ui.accent").toHex(), "#667788");

    reloaded.resetOverrides();
    EXPECT_NE(reloaded.activeTheme().color("ui.accent").toHex(), "#667788");

    std::filesystem::remove_all(tempDir);
}

}
