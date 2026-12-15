#pragma once

#include "synapse/core/events/IEventBus.hpp"
#include "synapse/core/filesystem/IFileSystem.hpp"
#include "synapse/core/i18n/ILocalizationService.hpp"

#include <nlohmann/json.hpp>
#include <unordered_map>

namespace synapse::core::i18n {

class JsonLocalizationService final : public ILocalizationService {
public:
    JsonLocalizationService(
        const filesystem::IFileSystem& fileSystem,
        events::IEventBus* eventBus = nullptr);

    bool loadDirectory(const std::filesystem::path& directory) override;
    bool setLocale(const std::string& localeCode) override;
    std::string activeLocale() const override;
    std::vector<LocaleInfo> availableLocales() const override;
    std::string translate(const std::string& key) const override;
    std::string format(
        const std::string& key,
        const std::unordered_map<std::string, std::string>& params) const override;

private:
    struct LocaleCatalog {
        LocaleInfo info;
        std::unordered_map<std::string, std::string> entries;
    };

    static void flattenObject(
        const nlohmann::json& node,
        const std::string& prefix,
        std::unordered_map<std::string, std::string>& out);

    const filesystem::IFileSystem& fileSystem_;
    events::IEventBus* eventBus_{nullptr};
    std::unordered_map<std::string, LocaleCatalog> catalogs_;
    std::string activeLocale_{"en"};
    std::string fallbackLocale_{"en"};
};

}
