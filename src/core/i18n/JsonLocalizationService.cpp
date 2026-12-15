#include "synapse/core/i18n/JsonLocalizationService.hpp"
#include "synapse/core/events/Events.hpp"

#include <algorithm>

namespace synapse::core::i18n {

JsonLocalizationService::JsonLocalizationService(
    const filesystem::IFileSystem& fileSystem,
    events::IEventBus* eventBus)
    : fileSystem_(fileSystem), eventBus_(eventBus) {}

void JsonLocalizationService::flattenObject(
    const nlohmann::json& node,
    const std::string& prefix,
    std::unordered_map<std::string, std::string>& out) {
    if (!node.is_object()) {
        return;
    }
    for (auto it = node.begin(); it != node.end(); ++it) {
        if (it.key() == "_meta") {
            continue;
        }
        const std::string key = prefix.empty() ? it.key() : prefix + "." + it.key();
        if (it.value().is_object()) {
            flattenObject(it.value(), key, out);
        } else if (it.value().is_string()) {
            out[key] = it.value().get<std::string>();
        }
    }
}

bool JsonLocalizationService::loadDirectory(const std::filesystem::path& directory) {
    if (!fileSystem_.isDirectory(directory)) {
        return false;
    }

    catalogs_.clear();
    const auto tree = fileSystem_.listTree(directory, 1);
    for (const auto& entry : tree.children) {
        if (entry.isDirectory || entry.path.extension() != ".json") {
            continue;
        }
        const auto raw = fileSystem_.readText(entry.path);
        if (!raw.has_value()) {
            continue;
        }
        nlohmann::json parsed;
        try {
            parsed = nlohmann::json::parse(*raw);
        } catch (const nlohmann::json::exception&) {
            continue;
        }
        if (!parsed.is_object()) {
            continue;
        }

        const std::string code = entry.path.stem().string();
        LocaleCatalog catalog;
        catalog.info.code = code;
        catalog.info.displayName = code;
        if (parsed.contains("_meta") && parsed["_meta"].is_object()) {
            const auto& meta = parsed["_meta"];
            if (meta.contains("name") && meta["name"].is_string()) {
                catalog.info.displayName = meta["name"].get<std::string>();
            }
        }
        flattenObject(parsed, "", catalog.entries);
        catalogs_[code] = std::move(catalog);
    }

    if (catalogs_.empty()) {
        return false;
    }

    if (!catalogs_.contains(activeLocale_)) {
        if (catalogs_.contains(fallbackLocale_)) {
            activeLocale_ = fallbackLocale_;
        } else {
            activeLocale_ = catalogs_.begin()->first;
        }
    }
    return true;
}

bool JsonLocalizationService::setLocale(const std::string& localeCode) {
    if (!catalogs_.contains(localeCode)) {
        return false;
    }
    if (activeLocale_ == localeCode) {
        return true;
    }
    activeLocale_ = localeCode;
    if (eventBus_ != nullptr) {
        eventBus_->publish(events::LocaleChangedEvent{activeLocale_});
    }
    return true;
}

std::string JsonLocalizationService::activeLocale() const {
    return activeLocale_;
}

std::vector<LocaleInfo> JsonLocalizationService::availableLocales() const {
    std::vector<LocaleInfo> locales;
    locales.reserve(catalogs_.size());
    for (const auto& [code, catalog] : catalogs_) {
        locales.push_back(catalog.info);
    }
    std::sort(locales.begin(), locales.end(),
              [](const LocaleInfo& lhs, const LocaleInfo& rhs) {
                  return lhs.code < rhs.code;
              });
    return locales;
}

std::string JsonLocalizationService::translate(const std::string& key) const {
    if (const auto it = catalogs_.find(activeLocale_); it != catalogs_.end()) {
        if (const auto entry = it->second.entries.find(key); entry != it->second.entries.end()) {
            return entry->second;
        }
    }
    if (const auto fb = catalogs_.find(fallbackLocale_); fb != catalogs_.end()) {
        if (const auto entry = fb->second.entries.find(key); entry != fb->second.entries.end()) {
            return entry->second;
        }
    }
    return key;
}

std::string JsonLocalizationService::format(
    const std::string& key,
    const std::unordered_map<std::string, std::string>& params) const {
    std::string result = translate(key);
    for (const auto& [name, value] : params) {
        const std::string token = "{" + name + "}";
        std::size_t pos = 0;
        while ((pos = result.find(token, pos)) != std::string::npos) {
            result.replace(pos, token.size(), value);
            pos += value.size();
        }
    }
    return result;
}

}
