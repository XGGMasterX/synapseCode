#pragma once

#include "synapse/core/theme/ColorRgba.hpp"

#include <map>
#include <nlohmann/json.hpp>
#include <string>

namespace synapse::core::theme {

struct ThemeInfo {
    std::string id;
    std::string name;
    std::string variant{"dark"};
};

struct ThemeDefinition {
    ThemeInfo info;
    std::map<std::string, ColorRgba> colors;

    ColorRgba color(const std::string& key, ColorRgba fallback = ColorRgba{}) const {
        if (const auto it = colors.find(key); it != colors.end()) {
            return it->second;
        }
        return fallback;
    }

    nlohmann::json toJson() const {
        nlohmann::json colorMap = nlohmann::json::object();
        for (const auto& [key, val] : colors) {
            colorMap[key] = val.toHex();
        }
        return nlohmann::json{
            {"id", info.id},
            {"name", info.name},
            {"variant", info.variant},
            {"colors", colorMap},
        };
    }
};

}
