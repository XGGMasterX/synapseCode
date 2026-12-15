#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace synapse::core::i18n {

struct LocaleInfo {
    std::string code;
    std::string displayName;
};

class ILocalizationService {
public:
    virtual ~ILocalizationService() = default;

    virtual bool loadDirectory(const std::filesystem::path& directory) = 0;
    virtual bool setLocale(const std::string& localeCode) = 0;
    virtual std::string activeLocale() const = 0;
    virtual std::vector<LocaleInfo> availableLocales() const = 0;
    virtual std::string translate(const std::string& key) const = 0;
    virtual std::string format(
        const std::string& key,
        const std::unordered_map<std::string, std::string>& params) const = 0;
};

}
