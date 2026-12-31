#include "vkFont.h"
#include <string>
#include <vector>
#include <iterator>
#include <cstddef>
#include <algorithm>
#define STB_TRUETYPE_IMPLEMENTATION
#include <fstream>
#include <ios>
#include <stb/stb_truetype.h>


bool salf::vk::buildFontAtlas(FontAtlas& out, const std::string& ttfPath) {
    std::ifstream stream(ttfPath, std::ios::binary);
    if (!stream) return false;
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(stream)), {});

    stbtt_fontinfo info;
    if (!stbtt_InitFont(&info, data.data(), stbtt_GetFontOffsetForIndex(data.data(), 0))) return false;
    const float scale = stbtt_ScaleForPixelHeight(&info, out.bakePx);
    int asc;
    int desc;
    int gap;
    stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
    out.ascent = asc * scale;
    const int width = out.width;
    const int height = out.height;
    const int pad = static_cast<int>(out.spread);
    out.rgba.assign(size_t(width) * height * 4, 0);
    int x = 1;
    int y = 1;
    int currentRowHeight = 0;
    const int firstCodepoint = 32;
    const int lastCodepoint = 126;
    for (int codepoint = firstCodepoint; codepoint <= lastCodepoint; codepoint++) {
        int glyphWidth = 0;
        int glyphHeight = 0;
        int glyphOffsetX = 0;
        int glyphOffsetY = 0;

        unsigned char* distanceFieldBitmap = stbtt_GetCodepointSDF(&info, scale, codepoint, pad, 128,
                                                                   128.0f / static_cast<float>(pad), &glyphWidth,
                                                                   &glyphHeight, &glyphOffsetX, &glyphOffsetY);
        int advanceWidth = 0;
        int leftSideBearing = 0;
        stbtt_GetCodepointHMetrics(&info, codepoint, &advanceWidth, &leftSideBearing);
        Glyph& glyph = out.glyphs[codepoint];
        glyph.advance = static_cast<float>(advanceWidth) * scale;
        if (distanceFieldBitmap == nullptr) {
            continue;
        }
        if (x + glyphWidth + 1 > width) {
            x = 1;
            y += currentRowHeight + 1;
            currentRowHeight = 0;
        }
        if (y + glyphHeight + 1 > height) {
            stbtt_FreeSDF(distanceFieldBitmap, nullptr);
            return false;
        }

        for (int row = 0; row < glyphHeight; row++) {
            for (int column = 0; column < glyphWidth; column++) {
                const size_t atlasPixelIndex = (static_cast<size_t>(y + row) * width + (x + column)) * 4;
                const unsigned char distanceValue = distanceFieldBitmap[row * glyphWidth + column];

                out.rgba[atlasPixelIndex + 0] = distanceValue;
                out.rgba[atlasPixelIndex + 1] = 255;
                out.rgba[atlasPixelIndex + 2] = 255;
                out.rgba[atlasPixelIndex + 3] = 255;
            }
        }

        glyph.uvMin[0] = static_cast<float>(x) / static_cast<float>(width);
        glyph.uvMin[1] = static_cast<float>(y) / static_cast<float>(height);
        glyph.uvMax[0] = static_cast<float>(x + glyphWidth) / static_cast<float>(width);
        glyph.uvMax[1] = static_cast<float>(y + glyphHeight) / static_cast<float>(height);


        glyph.size[0] = static_cast<float>(glyphWidth);
        glyph.size[1] = static_cast<float>(glyphHeight);
        glyph.offset[0] = static_cast<float>(glyphOffsetX);
        glyph.offset[1] = static_cast<float>(glyphOffsetY);

        stbtt_FreeSDF(distanceFieldBitmap, nullptr);

        x += glyphWidth + 1;
        currentRowHeight = std::max(currentRowHeight, glyphHeight);
    }
    return true;
}