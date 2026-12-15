#include "ui_draw.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

float distPointToSegment(float px, float py, float x0, float y0, float x1, float y1) {
    const float vx = x1 - x0;
    const float vy = y1 - y0;
    const float wx = px - x0;
    const float wy = py - y0;
    const float c1 = wx * vx + wy * vy;
    if (c1 <= 0.0f) return std::hypot(px - x0, py - y0);
    const float c2 = vx * vx + vy * vy;
    if (c2 <= c1) return std::hypot(px - x1, py - y1);
    const float t = c1 / c2;
    return std::hypot(px - (x0 + t * vx), py - (y0 + t * vy));
}

} // namespace

UiDraw::~UiDraw() {
    shutdown();
}

bool UiDraw::init(SDL_Renderer* renderer, const Assets* assets,
                  const std::string& fontPath, float textScale) {
    shutdown();
    renderer_ = renderer;
    assets_ = assets;
    fontPath_ = fontPath;
    textScale_ = std::max(0.5f, textScale);
    if (!fontPath_.empty()) {
        return fontFor(14) != nullptr;
    }
    return true;
}

void UiDraw::shutdown() {
    clearTextCache();
    for (auto& kv : fonts_) {
        if (kv.second) TTF_CloseFont(kv.second);
    }
    fonts_.clear();
    for (auto& kv : boldFonts_) {
        if (kv.second) TTF_CloseFont(kv.second);
    }
    boldFonts_.clear();
    renderer_ = nullptr;
    assets_ = nullptr;
}

void UiDraw::setBoldFontPath(const std::string& path) {
    if (boldFontPath_ == path) return;
    boldFontPath_ = path;
    for (auto& kv : boldFonts_) {
        if (kv.second) TTF_CloseFont(kv.second);
    }
    boldFonts_.clear();
    clearTextCache();
}

void UiDraw::setTextScale(float scale) {
    const float clamped = std::max(0.5f, scale);
    if (std::abs(clamped - textScale_) < 0.001f) return;
    textScale_ = clamped;
    clearTextCache();
}

void UiDraw::clearTextCache() {
    for (auto& kv : textCache_) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    textCache_.clear();
    for (auto& kv : glyphCache_) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    glyphCache_.clear();
}

float UiDraw::snapCoord(float v) const {
    return std::round(v * textScale_) / textScale_;
}

float UiDraw::snapSize(float v, float minPx) const {
    const float px = std::max(minPx, std::round(v * textScale_));
    return px / textScale_;
}

SDL_FRect UiDraw::snapRect(const SDL_FRect& r) const {
    const float x0 = std::round(r.x * textScale_);
    const float y0 = std::round(r.y * textScale_);
    const float minW = (r.w > 0.0f) ? 1.0f : 0.0f;
    const float minH = (r.h > 0.0f) ? 1.0f : 0.0f;
    const float x1 = std::max(x0 + minW, std::round((r.x + r.w) * textScale_));
    const float y1 = std::max(y0 + minH, std::round((r.y + r.h) * textScale_));
    const float inv = 1.0f / textScale_;
    return SDL_FRect{x0 * inv, y0 * inv, (x1 - x0) * inv, (y1 - y0) * inv};
}

float UiDraw::borderThickness(float logicalPx) const {
    const float px = std::max(1.0f, std::round(logicalPx * textScale_));
    return px / textScale_;
}

void UiDraw::drawHLine(float x0, float x1, float y, SDL_Color color, float thickness) {
    if (!renderer_ || color.a == 0) return;
    if (x1 < x0) std::swap(x0, x1);
    const float sx0 = std::round(x0 * textScale_);
    const float sx1 = std::max(sx0 + 1.0f, std::round(x1 * textScale_));
    const float sy = std::round(y * textScale_);
    const float th = std::max(1.0f, std::round(thickness * textScale_));
    const float inv = 1.0f / textScale_;
    SDL_FRect r{sx0 * inv, sy * inv, (sx1 - sx0) * inv, th * inv};
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(renderer_, &r);
}

void UiDraw::drawVLine(float x, float y0, float y1, SDL_Color color, float thickness) {
    if (!renderer_ || color.a == 0) return;
    if (y1 < y0) std::swap(y0, y1);
    const float sx = std::round(x * textScale_);
    const float sy0 = std::round(y0 * textScale_);
    const float sy1 = std::max(sy0 + 1.0f, std::round(y1 * textScale_));
    const float tw = std::max(1.0f, std::round(thickness * textScale_));
    const float inv = 1.0f / textScale_;
    SDL_FRect r{sx * inv, sy0 * inv, tw * inv, (sy1 - sy0) * inv};
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(renderer_, &r);
}

void UiDraw::strokeRect(const SDL_FRect& rect, SDL_Color color, float thickness) {
    if (!renderer_ || color.a == 0 || rect.w <= 0.0f || rect.h <= 0.0f) return;
    const float x0 = std::round(rect.x * textScale_);
    const float y0 = std::round(rect.y * textScale_);
    const float x1 = std::max(x0 + 1.0f, std::round((rect.x + rect.w) * textScale_));
    const float y1 = std::max(y0 + 1.0f, std::round((rect.y + rect.h) * textScale_));
    const float pxW = x1 - x0;
    const float pxH = y1 - y0;
    const float bt = std::min(std::max(1.0f, std::round(thickness * textScale_)),
                              std::min(pxW, pxH) * 0.5f);
    const float inv = 1.0f / textScale_;
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);

    SDL_FRect top{x0 * inv, y0 * inv, pxW * inv, bt * inv};
    SDL_RenderFillRect(renderer_, &top);
    if (pxH > bt) {
        SDL_FRect bot{x0 * inv, (y1 - bt) * inv, pxW * inv, bt * inv};
        SDL_RenderFillRect(renderer_, &bot);
    }
    const float sideH = pxH - 2.0f * bt;
    if (sideH > 0.0f) {
        SDL_FRect left{x0 * inv, (y0 + bt) * inv, bt * inv, sideH * inv};
        SDL_RenderFillRect(renderer_, &left);
        if (pxW > bt) {
            SDL_FRect right{(x1 - bt) * inv, (y0 + bt) * inv, bt * inv, sideH * inv};
            SDL_RenderFillRect(renderer_, &right);
        }
    }
}

SDL_Texture* UiDraw::glyphTexture(GlyphKind kind, int pxSize, float paramA, float paramB) {
    if (!renderer_ || pxSize <= 0) return nullptr;
    const int pA = int(std::lround(paramA * 100.0f));
    const int pB = int(std::lround(paramB * 100.0f));
    const std::string key = std::to_string(int(kind)) + "#" + std::to_string(pxSize) + "#" +
                            std::to_string(pA) + "#" + std::to_string(pB);
    auto it = glyphCache_.find(key);
    if (it != glyphCache_.end()) return it->second;

    SDL_Surface* surf = SDL_CreateSurface(pxSize, pxSize, SDL_PIXELFORMAT_RGBA32);
    if (!surf) return nullptr;
    if (SDL_MUSTLOCK(surf)) SDL_LockSurface(surf);

    const float s = float(pxSize);
    const float center = s * 0.5f;
    for (int iy = 0; iy < pxSize; ++iy) {
        uint8_t* row = static_cast<uint8_t*>(surf->pixels) + iy * surf->pitch;
        const float py = float(iy) + 0.5f;
        for (int ix = 0; ix < pxSize; ++ix) {
            const float px = float(ix) + 0.5f;
            float cov = 0.0f;
            if (kind == GlyphKind::Check) {
                const float x0 = 0.18f * s;
                const float y0 = 0.53f * s;
                const float x1 = 0.41f * s;
                const float y1 = 0.77f * s;
                const float x2 = 0.83f * s;
                const float y2 = 0.25f * s;
                const float r = std::max(0.75f, 0.092f * s);
                const float d = std::min(distPointToSegment(px, py, x0, y0, x1, y1),
                                         distPointToSegment(px, py, x1, y1, x2, y2));
                cov = std::clamp(0.5f - (d - r), 0.0f, 1.0f);
            } else if (kind == GlyphKind::Chevron) {
                const float x0 = 0.34f * s;
                const float y0 = 0.20f * s;
                const float x1 = 0.68f * s;
                const float y1 = 0.50f * s;
                const float x2 = 0.34f * s;
                const float y2 = 0.80f * s;
                const float r = std::max(0.70f, 0.085f * s);
                const float d = std::min(distPointToSegment(px, py, x0, y0, x1, y1),
                                         distPointToSegment(px, py, x1, y1, x2, y2));
                cov = std::clamp(0.5f - (d - r), 0.0f, 1.0f);
            } else if (kind == GlyphKind::Disc) {
                const float d = std::hypot(px - center, py - center);
                cov = std::clamp(0.5f - (d - paramA), 0.0f, 1.0f);
            } else if (kind == GlyphKind::Ring) {
                const float rMid = 0.5f * (paramA + paramB);
                const float halfW = std::max(0.5f, 0.5f * (paramB - paramA));
                const float d = std::abs(std::hypot(px - center, py - center) - rMid);
                cov = std::clamp(0.5f - (d - halfW), 0.0f, 1.0f);
            }
            const uint8_t a = uint8_t(std::lround(cov * 255.0f));
            row[ix * 4 + 0] = 255;
            row[ix * 4 + 1] = 255;
            row[ix * 4 + 2] = 255;
            row[ix * 4 + 3] = a;
        }
    }

    if (SDL_MUSTLOCK(surf)) SDL_UnlockSurface(surf);
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surf);
    SDL_DestroySurface(surf);
    if (tex) {
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
        if (glyphCache_.size() > 128) {
            for (auto& kv : glyphCache_) {
                if (kv.second) SDL_DestroyTexture(kv.second);
            }
            glyphCache_.clear();
        }
        glyphCache_[key] = tex;
    }
    return tex;
}

void UiDraw::blitGlyphCentered(SDL_Texture* tex, float cx, float cy, SDL_Color color) {
    if (!renderer_ || !tex || color.a == 0) return;
    float tw = 0.0f;
    float th = 0.0f;
    SDL_GetTextureSize(tex, &tw, &th);
    const float inv = 1.0f / textScale_;
    const float lw = tw * inv;
    const float lh = th * inv;
    SDL_FRect dst{snapCoord(cx - lw * 0.5f), snapCoord(cy - lh * 0.5f), lw, lh};
    SDL_SetTextureColorMod(tex, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(tex, color.a);
    SDL_RenderTexture(renderer_, tex, nullptr, &dst);
    SDL_SetTextureColorMod(tex, 255, 255, 255);
    SDL_SetTextureAlphaMod(tex, 255);
}

void UiDraw::drawCheckmark(float cx, float cy, float size, SDL_Color color) {
    const int pxSize = std::max(8, int(std::lround(size * textScale_)));
    blitGlyphCentered(glyphTexture(GlyphKind::Check, pxSize, 0.0f, 0.0f), cx, cy, color);
}

void UiDraw::drawChevron(float cx, float cy, float size, SDL_Color color) {
    const int pxSize = std::max(8, int(std::lround(size * textScale_)));
    blitGlyphCentered(glyphTexture(GlyphKind::Chevron, pxSize, 0.0f, 0.0f), cx, cy, color);
}

void UiDraw::drawRadioMark(float cx, float cy, float radius, bool exact,
                           SDL_Color ringColor, SDL_Color dotColor, SDL_Color haloColor) {
    if (exact && haloColor.a > 0) {
        const float haloR = radius * 1.12f * textScale_;
        const int haloPx = std::max(8, int(std::ceil(haloR * 2.0f)) + 2);
        blitGlyphCentered(glyphTexture(GlyphKind::Disc, haloPx, haloR, 0.0f), cx, cy, haloColor);
    }
    const float outerR = (exact ? radius : radius * 0.90f) * textScale_;
    const float strokePx = std::max(1.0f, (exact ? 0.95f : 1.35f) * textScale_);
    const float innerR = std::max(0.5f, outerR - strokePx);
    const int ringPx = std::max(8, int(std::ceil(outerR * 2.0f)) + 2);
    blitGlyphCentered(glyphTexture(GlyphKind::Ring, ringPx, innerR, outerR), cx, cy, ringColor);
    if (exact && dotColor.a > 0) {
        const float dotR = std::max(1.4f, radius * 0.52f) * textScale_;
        const int dotPx = std::max(6, int(std::ceil(dotR * 2.0f)) + 2);
        blitGlyphCentered(glyphTexture(GlyphKind::Disc, dotPx, dotR, 0.0f), cx, cy, dotColor);
    }
}

TTF_Font* UiDraw::fontFor(int size, bool bold) {
    const int px = std::max(1, int(std::lround(float(size) * textScale_)));
    std::map<int, TTF_Font*>& cache = bold ? boldFonts_ : fonts_;
    auto it = cache.find(px);
    if (it != cache.end()) return it->second;
    const std::string& path = (bold && !boldFontPath_.empty()) ? boldFontPath_ : fontPath_;
    if (path.empty()) return nullptr;
    TTF_Font* f = TTF_OpenFont(path.c_str(), float(px));
    if (f) {
        if (bold && boldFontPath_.empty()) {
            TTF_SetFontStyle(f, TTF_STYLE_BOLD);
        }
        cache[px] = f;
    }
    return f;
}

SDL_Texture* UiDraw::textTexture(const std::string& text, int size, SDL_Color color, bool bold) {
    if (!renderer_ || text.empty()) return nullptr;
    const int px = std::max(1, int(std::lround(float(size) * textScale_)));
    const std::string key = text + "#" + std::to_string(px) + "#" +
                            std::to_string(color.r) + "," + std::to_string(color.g) + "," +
                            std::to_string(color.b) + "#" + (bold ? "b" : "r");
    auto it = textCache_.find(key);
    if (it != textCache_.end()) return it->second;

    TTF_Font* font = fontFor(size, bold);
    if (!font) return nullptr;

    SDL_Color opaque{color.r, color.g, color.b, 255};
    SDL_Surface* surf = TTF_RenderText_Blended(font, text.c_str(), text.size(), opaque);
    if (!surf) return nullptr;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surf);
    SDL_DestroySurface(surf);
    if (tex) {
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
        // Prevent unbounded growth across long-lived game sessions / name entry edits.
        if (textCache_.size() > 1024) clearTextCache();
        textCache_[key] = tex;
    }
    return tex;
}

void UiDraw::drawText(const std::string& text, float x, float y, int size,
                      SDL_Color color, int align, bool bold) {
    if (!renderer_ || text.empty() || color.a == 0 || !fontFor(size, bold)) return;
    SDL_Texture* tex = textTexture(text, size, color, bold);
    if (!tex) return;
    const float inv = 1.0f / textScale_;
    float tw = 0.0f;
    float th = 0.0f;
    SDL_GetTextureSize(tex, &tw, &th);
    tw *= inv;
    th *= inv;
    float dx = x;
    if (align == 1) dx -= tw * 0.5f;
    else if (align == 2) dx -= tw;
    SDL_FRect dst{snapCoord(dx), snapCoord(y), tw, th};
    SDL_SetTextureAlphaMod(tex, color.a);
    SDL_RenderTexture(renderer_, tex, nullptr, &dst);
    SDL_SetTextureAlphaMod(tex, 255);
}

void UiDraw::drawTextShadow(const std::string& text, float x, float y, int size,
                            SDL_Color color, int align) {
    drawText(text, x + 1.5f, y + 1.5f, size, SDL_Color{0, 0, 0, 190}, align);
    drawText(text, x, y, size, color, align);
}

void UiDraw::drawTextOutlined(const std::string& text, float x, float y, int size,
                              SDL_Color fill, SDL_Color outline, int align,
                              float outlinePx, float shadowAlpha, bool bold) {
    if (!renderer_ || text.empty() || (fill.a == 0 && outline.a == 0)) return;
    const float r = std::max(0.75f, outlinePx);
    if (shadowAlpha > 0.01f && outline.a > 0) {
        const Uint8 sa = Uint8(std::clamp(float(outline.a) * shadowAlpha, 0.0f, 255.0f));
        if (sa > 0) {
            drawText(text, x + r * 0.55f, y + r * 0.85f, size,
                     SDL_Color{12, 34, 78, sa}, align, bold);
        }
    }
    if (outline.a > 0) {
        static constexpr float kDir12[12][2] = {
            {1.0f, 0.0f},         {0.866f, 0.5f},     {0.5f, 0.866f},
            {0.0f, 1.0f},         {-0.5f, 0.866f},    {-0.866f, 0.5f},
            {-1.0f, 0.0f},        {-0.866f, -0.5f},   {-0.5f, -0.866f},
            {0.0f, -1.0f},        {0.5f, -0.866f},    {0.866f, -0.5f},
        };
        if (r > 1.8f) {
            const float rInner = r * 0.52f;
            for (int i = 0; i < 12; i += 2) {
                drawText(text, x + kDir12[i][0] * rInner, y + kDir12[i][1] * rInner,
                         size, outline, align, bold);
            }
        }
        for (const auto& d : kDir12) {
            drawText(text, x + d[0] * r, y + d[1] * r, size, outline, align, bold);
        }
    }
    if (fill.a > 0) {
        drawText(text, x, y, size, fill, align, bold);
    }
}

float UiDraw::textWidth(const std::string& text, int size, bool bold) {
    if (text.empty()) return 0.0f;
    TTF_Font* font = fontFor(size, bold);
    if (!font) return 0.0f;
    int w = 0;
    int h = 0;
    TTF_GetStringSize(font, text.c_str(), text.size(), &w, &h);
    return float(w) / textScale_;
}

float UiDraw::lineHeight(int size, bool bold) {
    TTF_Font* font = fontFor(size, bold);
    if (!font) return float(size) * 1.3f;
    return float(TTF_GetFontHeight(font)) / textScale_;
}

float UiDraw::drawWrappedText(const std::string& text, float x, float y, float maxWidth,
                              int size, SDL_Color color, float lineSpacing) {
    if (text.empty()) return y;
    const float step = std::max(float(size) * 1.15f, lineHeight(size) * (lineSpacing * 0.78f));
    float curY = y;

    size_t pos = 0;
    while (pos <= text.size()) {
        size_t nl = text.find('\n', pos);
        const std::string para = (nl == std::string::npos)
                                     ? text.substr(pos)
                                     : text.substr(pos, nl - pos);
        if (para.empty()) {
            curY += step * 0.65f;
        } else {
            std::string line;
            size_t i = 0;
            while (i < para.size()) {
                while (i < para.size() && para[i] == ' ') ++i;
                if (i >= para.size()) break;
                size_t j = i;
                while (j < para.size() && para[j] != ' ') ++j;
                const std::string word = para.substr(i, j - i);
                const std::string candidate = line.empty() ? word : (line + " " + word);
                if (!line.empty() && textWidth(candidate, size) > maxWidth) {
                    drawText(line, x, curY, size, color);
                    curY += step;
                    line.clear();
                } else if (!line.empty()) {
                    line = candidate;
                    i = j;
                    continue;
                }
                if (textWidth(word, size) > maxWidth) {
                    // Break an oversized unbroken word along UTF-8 codepoint boundaries.
                    std::string chunk;
                    size_t wi = 0;
                    while (wi < word.size()) {
                        const unsigned char lead = static_cast<unsigned char>(word[wi]);
                        size_t clen = 1;
                        if ((lead & 0xE0u) == 0xC0u) clen = 2;
                        else if ((lead & 0xF0u) == 0xE0u) clen = 3;
                        else if ((lead & 0xF8u) == 0xF0u) clen = 4;
                        clen = std::min(clen, word.size() - wi);
                        const std::string cp = word.substr(wi, clen);
                        if (!chunk.empty() && textWidth(chunk + cp, size) > maxWidth) {
                            drawText(chunk, x, curY, size, color);
                            curY += step;
                            chunk = cp;
                        } else {
                            chunk += cp;
                        }
                        wi += clen;
                    }
                    line = chunk;
                } else {
                    line = word;
                }
                i = j;
            }
            if (!line.empty()) {
                drawText(line, x, curY, size, color);
                curY += step;
            }
        }
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }
    return curY;
}

void UiDraw::drawBitmapText(const std::string& text, float x, float y, float scale, SDL_Color color) {
    if (!renderer_) return;
    if (!assets_ || !assets_->fontAtlas() || assets_->layout().fontChars.empty()) {
        drawText(text, x, y, std::max(10, int(18 * scale)), color);
        return;
    }
    SDL_Texture* tex = assets_->fontAtlas();
    SDL_SetTextureColorMod(tex, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(tex, color.a);
    const float fx = (assets_->layout().fontScaleX > 0.0f) ? (1.0f / assets_->layout().fontScaleX) : 1.0f;
    const float fy = (assets_->layout().fontScaleY > 0.0f) ? (1.0f / assets_->layout().fontScaleY) : 1.0f;
    float cx = x;
    for (char c : text) {
        auto it = assets_->layout().fontChars.find(c);
        if (it == assets_->layout().fontChars.end()) {
            if (c == ' ') cx += 8.0f * scale;
            continue;
        }
        const SDL_FRect& src = it->second;
        SDL_FRect dst{cx, y, src.w * fx * scale, src.h * fy * scale};
        SDL_RenderTexture(renderer_, tex, &src, &dst);
        cx += dst.w;
    }
    SDL_SetTextureColorMod(tex, 255, 255, 255);
    SDL_SetTextureAlphaMod(tex, 255);
}

float UiDraw::bitmapWidth(const std::string& text, float scale) {
    if (!assets_ || !assets_->fontAtlas() || assets_->layout().fontChars.empty()) {
        return textWidth(text, std::max(10, int(18 * scale)));
    }
    const float fx = (assets_->layout().fontScaleX > 0.0f) ? (1.0f / assets_->layout().fontScaleX) : 1.0f;
    float w = 0.0f;
    for (char c : text) {
        auto it = assets_->layout().fontChars.find(c);
        if (it != assets_->layout().fontChars.end()) w += it->second.w * fx * scale;
        else if (c == ' ') w += 8.0f * scale;
    }
    return w;
}

float UiDraw::bitmapHeight(const std::string& text, float scale) {
    if (!assets_ || !assets_->fontAtlas() || assets_->layout().fontChars.empty()) {
        return 18.0f * scale;
    }
    const float fy = (assets_->layout().fontScaleY > 0.0f) ? (1.0f / assets_->layout().fontScaleY) : 1.0f;
    float h = 0.0f;
    for (char c : text) {
        auto it = assets_->layout().fontChars.find(c);
        if (it != assets_->layout().fontChars.end()) h = std::max(h, it->second.h * fy * scale);
    }
    return h > 0.0f ? h : 18.0f * scale;
}

void UiDraw::drawBitmapTextOutlined(const std::string& text, float x, float y, float scale,
                                    SDL_Color fill, SDL_Color outline) {
    const float o = std::max(1.0f, bitmapHeight(text, scale) / 45.0f);
    static const float offs[8][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1},
        {-1, -1}, {1, -1}, {-1, 1}, {1, 1},
    };
    for (const auto& d : offs) {
        drawBitmapText(text, x + d[0] * o, y + d[1] * o, scale, outline);
    }
    drawBitmapText(text, x, y, scale, fill);
}

void UiDraw::drawGradientRect(float x, float y, float w, float h, SDL_Color top, SDL_Color bottom) {
    if (!renderer_) return;
    auto f = [](SDL_Color c) {
        return SDL_FColor{float(c.r) / 255.0f, float(c.g) / 255.0f,
                          float(c.b) / 255.0f, float(c.a) / 255.0f};
    };
    SDL_Vertex v[4] = {};
    v[0].position = SDL_FPoint{x, y};
    v[0].color = f(top);
    v[1].position = SDL_FPoint{x + w, y};
    v[1].color = f(top);
    v[2].position = SDL_FPoint{x + w, y + h};
    v[2].color = f(bottom);
    v[3].position = SDL_FPoint{x, y + h};
    v[3].color = f(bottom);
    const int indices[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(renderer_, nullptr, v, 4, indices, 6);
}

void UiDraw::drawBackdropDim(float w, float h, Uint8 alpha) {
    if (!renderer_) return;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, 5, 10, 18, alpha);
    SDL_FRect full{0, 0, w, h};
    SDL_RenderFillRect(renderer_, &full);
}

void UiDraw::drawCardPanel(float x, float y, float w, float h, SDL_Color border) {
    if (!renderer_) return;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    const SDL_FRect p = snapRect(SDL_FRect{x, y, w, h});
    const SDL_FRect shadow = snapRect(SDL_FRect{p.x + 6.0f, p.y + 8.0f, p.w, p.h});
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 125);
    SDL_RenderFillRect(renderer_, &shadow);

    drawGradientRect(p.x, p.y, p.w, p.h, SDL_Color{22, 33, 52, 248}, SDL_Color{10, 16, 28, 250});

    strokeRect(p, border, 1.0f);
    const float bt = borderThickness(1.0f);
    const SDL_FRect inner{p.x + bt, p.y + bt,
                          std::max(1.0f, p.w - 2.0f * bt), std::max(1.0f, p.h - 2.0f * bt)};
    strokeRect(inner, SDL_Color{255, 255, 255, 28}, 1.0f);
}

void UiDraw::drawModernButton(const SDL_FRect& r, const std::string& label, int fontSize,
                              bool hover, bool primary, bool danger, bool disabled) {
    if (!renderer_) return;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_Color top{28, 42, 64, 245};
    SDL_Color bottom{16, 25, 39, 248};
    SDL_Color border{74, 108, 152, 235};
    SDL_Color txt{214, 226, 242, 255};

    if (disabled) {
        top = SDL_Color{22, 28, 38, 220};
        bottom = SDL_Color{16, 20, 28, 220};
        border = SDL_Color{55, 65, 82, 180};
        txt = SDL_Color{115, 128, 146, 255};
    } else if (danger) {
        top = hover ? SDL_Color{176, 56, 62, 255} : SDL_Color{138, 42, 48, 255};
        bottom = hover ? SDL_Color{122, 34, 40, 255} : SDL_Color{96, 26, 32, 255};
        border = hover ? SDL_Color{245, 130, 136, 255} : SDL_Color{198, 90, 96, 240};
        txt = SDL_Color{255, 246, 246, 255};
    } else if (primary) {
        top = hover ? SDL_Color{62, 140, 224, 255} : SDL_Color{42, 110, 188, 255};
        bottom = hover ? SDL_Color{30, 82, 152, 255} : SDL_Color{22, 62, 120, 255};
        border = hover ? SDL_Color{148, 212, 255, 255} : SDL_Color{96, 166, 232, 255};
        txt = SDL_Color{250, 253, 255, 255};
    } else if (hover) {
        top = SDL_Color{42, 68, 104, 250};
        bottom = SDL_Color{25, 42, 68, 250};
        border = SDL_Color{120, 180, 245, 255};
        txt = SDL_Color{255, 255, 255, 255};
    }

    const SDL_FRect sr = snapRect(r);
    const float bt = borderThickness(1.0f);
    drawGradientRect(sr.x, sr.y, sr.w, sr.h, top, bottom);
    strokeRect(sr, border, 1.0f);
    drawHLine(sr.x + bt, sr.x + sr.w - bt, sr.y + bt,
              SDL_Color{255, 255, 255, Uint8(disabled ? 10 : (hover ? 52 : 28))}, 1.0f);

    const float lh = lineHeight(fontSize);
    const float ty = sr.y + (sr.h - lh) * 0.5f;
    drawText(label, sr.x + sr.w * 0.5f, ty, fontSize, txt, 1);
}

void UiDraw::drawModernCheckbox(const SDL_FRect& r, const std::string& label, int fontSize,
                                bool checked, bool hover) {
    if (!renderer_) return;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    const float box = snapSize(std::min(16.0f, std::max(12.0f, float(fontSize) * 1.1f)), 10.0f);
    const SDL_FRect b{snapCoord(r.x + 2.0f), snapCoord(r.y + (r.h - box) * 0.5f), box, box};

    SDL_Color fillCol = checked
        ? (hover ? SDL_Color{56, 134, 218, 255} : SDL_Color{45, 118, 196, 255})
        : (hover ? SDL_Color{26, 38, 58, 255} : SDL_Color{18, 26, 40, 255});
    SDL_SetRenderDrawColor(renderer_, fillCol.r, fillCol.g, fillCol.b, fillCol.a);
    SDL_RenderFillRect(renderer_, &b);

    const SDL_Color borderCol = hover ? SDL_Color{140, 200, 255, 255}
                                      : (checked ? SDL_Color{110, 178, 245, 255}
                                                 : SDL_Color{88, 132, 182, 255});
    strokeRect(b, borderCol, 1.0f);

    if (checked) {
        drawCheckmark(b.x + b.w * 0.5f, b.y + b.h * 0.5f, box * 0.92f,
                      SDL_Color{245, 250, 255, 255});
    }

    const float ty = r.y + (r.h - lineHeight(fontSize)) * 0.5f;
    drawText(label, b.x + box + 8.0f, ty, fontSize,
             hover ? SDL_Color{255, 255, 255, 255} : SDL_Color{212, 224, 240, 255});
}

void UiDraw::drawModernTab(const SDL_FRect& r, const std::string& label, int fontSize,
                           bool active, bool hover) {
    if (!renderer_) return;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    const SDL_FRect sr = snapRect(r);
    SDL_Color border;
    if (active) {
        drawGradientRect(sr.x, sr.y, sr.w, sr.h, SDL_Color{45, 96, 162, 255}, SDL_Color{26, 56, 98, 255});
        border = SDL_Color{120, 190, 255, 255};
    } else {
        drawGradientRect(sr.x, sr.y, sr.w, sr.h,
                         hover ? SDL_Color{32, 48, 72, 245} : SDL_Color{20, 30, 46, 235},
                         hover ? SDL_Color{22, 34, 52, 245} : SDL_Color{14, 20, 32, 235});
        border = SDL_Color{Uint8(hover ? 96 : 58), Uint8(hover ? 140 : 82), Uint8(hover ? 196 : 114), 230};
    }
    strokeRect(sr, border, 1.0f);
    if (active) {
        const float bt = borderThickness(1.0f);
        drawHLine(sr.x + bt * 2.0f, sr.x + sr.w - bt * 2.0f, sr.y + sr.h - bt * 2.0f,
                  SDL_Color{130, 210, 255, 255}, 1.0f);
    }
    const float ty = sr.y + (sr.h - lineHeight(fontSize)) * 0.5f;
    drawText(label, sr.x + sr.w * 0.5f, ty, fontSize,
             active ? SDL_Color{250, 253, 255, 255}
                    : (hover ? SDL_Color{230, 240, 252, 255} : SDL_Color{176, 194, 218, 255}),
             1);
}

void UiDraw::drawModernBadge(const SDL_FRect& r, const std::string& label, int fontSize,
                             SDL_Color fill, SDL_Color border, SDL_Color textColor) {
    if (!renderer_) return;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    const SDL_FRect sr = snapRect(r);
    SDL_SetRenderDrawColor(renderer_, fill.r, fill.g, fill.b, fill.a);
    SDL_RenderFillRect(renderer_, &sr);
    strokeRect(sr, border, 1.0f);
    const float ty = sr.y + (sr.h - lineHeight(fontSize)) * 0.5f;
    drawText(label, sr.x + sr.w * 0.5f, ty, fontSize, textColor, 1);
}
