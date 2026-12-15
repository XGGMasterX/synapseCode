#pragma once

#include <algorithm>
#include <cstdio>
#include <optional>
#include <string>

namespace synapse::core::theme {

struct ColorRgba {
    float r{0.0f};
    float g{0.0f};
    float b{0.0f};
    float a{1.0f};

    static std::optional<ColorRgba> fromHex(const std::string& hex) {
        std::string s = hex;
        if (!s.empty() && s.front() == '#') {
            s.erase(s.begin());
        }
        if (s.size() != 6 && s.size() != 8) {
            return std::nullopt;
        }
        unsigned int rVal = 0;
        unsigned int gVal = 0;
        unsigned int bVal = 0;
        unsigned int aVal = 255;
        if (s.size() == 6) {
            if (std::sscanf(s.c_str(), "%02x%02x%02x", &rVal, &gVal, &bVal) != 3) {
                return std::nullopt;
            }
        } else {
            if (std::sscanf(s.c_str(), "%02x%02x%02x%02x", &rVal, &gVal, &bVal, &aVal) != 4) {
                return std::nullopt;
            }
        }
        return ColorRgba{
            static_cast<float>(rVal) / 255.0f,
            static_cast<float>(gVal) / 255.0f,
            static_cast<float>(bVal) / 255.0f,
            static_cast<float>(aVal) / 255.0f,
        };
    }

    std::string toHex(bool includeAlpha = false) const {
        const auto clampByte = [](float v) {
            return static_cast<unsigned int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
        };
        char buf[16];
        if (includeAlpha || a < 0.996f) {
            std::snprintf(
                buf,
                sizeof(buf),
                "#%02X%02X%02X%02X",
                clampByte(r),
                clampByte(g),
                clampByte(b),
                clampByte(a));
        } else {
            std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", clampByte(r), clampByte(g), clampByte(b));
        }
        return std::string(buf);
    }
};

}
