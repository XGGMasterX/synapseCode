#include "synapse/core/events/EventBus.hpp"
#include "synapse/core/events/Events.hpp"
#include "synapse/core/filesystem/LocalFileSystem.hpp"
#include "synapse/core/i18n/JsonLocalizationService.hpp"

#include <filesystem>
#include <gtest/gtest.h>

namespace {

std::filesystem::path i18nDir() {
    return std::filesystem::path(SYNAPSE_SOURCE_DIR) / "resources" / "i18n";
}

TEST(LocalizationTests, LoadsEnglishAndSpanishCatalogs) {
    synapse::core::events::EventBus bus;
    synapse::core::filesystem::LocalFileSystem fs;
    synapse::core::i18n::JsonLocalizationService i18n(fs, &bus);

    ASSERT_TRUE(i18n.loadDirectory(i18nDir()));
    EXPECT_EQ(i18n.activeLocale(), "en");
    EXPECT_GE(i18n.availableLocales().size(), 2U);
    EXPECT_EQ(i18n.translate("editor.title"), "CODE EDITOR");

    std::string publishedLocale;
    bus.subscribe<synapse::core::events::LocaleChangedEvent>(
        [&](const synapse::core::events::LocaleChangedEvent& ev) {
            publishedLocale = ev.localeCode;
        });

    ASSERT_TRUE(i18n.setLocale("es"));
    EXPECT_EQ(publishedLocale, "es");
    EXPECT_EQ(i18n.translate("editor.title"), "EDITOR DE CODIGO");
    EXPECT_EQ(
        i18n.format("editor.cursor_label", {{"line", "12"}, {"col", "4"}}),
        "Lin 12, Col 4");
}

TEST(LocalizationTests, FallsBackToKeyForUnknownEntries) {
    synapse::core::filesystem::LocalFileSystem fs;
    synapse::core::i18n::JsonLocalizationService i18n(fs);

    ASSERT_TRUE(i18n.loadDirectory(i18nDir()));
    EXPECT_EQ(i18n.translate("nonexistent.key"), "nonexistent.key");
    EXPECT_FALSE(i18n.setLocale("zz"));
}

}
