#pragma once
#include <string>
#include <vector>

namespace salf::vk {
    struct Glyph {
        float uvMin[2];
        float uvMax[2];
        float size[2];
        float offset[2];
        float advance;
    };

    struct FontAtlas {
        int width = 1024;
        int height = 1024;
        float bakePx = 48.0;
        float spread = 8.0;
        float ascent = 0;
        std::vector<uint8_t> rgba;
        Glyph glyphs[128] = {};
    };

    bool buildFontAtlas(FontAtlas& out, const std::string& ttfPath);
}
