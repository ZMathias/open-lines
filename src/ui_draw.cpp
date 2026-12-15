#include "ui_draw.h"

#include <algorithm>
#include <cmath>
#include <vector>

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
    renderer_ = nullptr;
    assets_ = nullptr;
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
}

TTF_Font* UiDraw::fontFor(int size) {
    const int px = std::max(1, int(std::lround(float(size) * textScale_)));
    auto it = fonts_.find(px);
    if (it != fonts_.end()) return it->second;
    if (fontPath_.empty()) return nullptr;
    TTF_Font* f = TTF_OpenFont(fontPath_.c_str(), float(px));
    if (f) fonts_[px] = f;
    return f;
}

SDL_Texture* UiDraw::textTexture(const std::string& text, int size, SDL_Color color) {
    if (!renderer_ || text.empty()) return nullptr;
    const int px = std::max(1, int(std::lround(float(size) * textScale_)));
    const std::string key = text + "#" + std::to_string(px) + "#" +
                            std::to_string(color.r) + "," + std::to_string(color.g) + "," +
                            std::to_string(color.b) + "," + std::to_string(color.a);
    auto it = textCache_.find(key);
    if (it != textCache_.end()) return it->second;

    TTF_Font* font = fontFor(size);
    if (!font) return nullptr;

    SDL_Surface* surf = TTF_RenderText_Blended(font, text.c_str(), text.size(), color);
    if (!surf) return nullptr;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surf);
    SDL_DestroySurface(surf);
    if (tex) {
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
        // Prevent unbounded growth across long-lived game sessions / name entry edits.
        if (textCache_.size() > 1024) clearTextCache();
        textCache_[key] = tex;
    }
    return tex;
}

void UiDraw::drawText(const std::string& text, float x, float y, int size,
                      SDL_Color color, int align) {
    if (!renderer_ || text.empty() || !fontFor(size)) return;
    SDL_Texture* tex = textTexture(text, size, color);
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
    SDL_FRect dst{dx, y, tw, th};
    SDL_RenderTexture(renderer_, tex, nullptr, &dst);
}

void UiDraw::drawTextShadow(const std::string& text, float x, float y, int size,
                            SDL_Color color, int align) {
    drawText(text, x + 1.5f, y + 1.5f, size, SDL_Color{0, 0, 0, 190}, align);
    drawText(text, x, y, size, color, align);
}

float UiDraw::textWidth(const std::string& text, int size) {
    if (text.empty()) return 0.0f;
    TTF_Font* font = fontFor(size);
    if (!font) return 0.0f;
    int w = 0;
    int h = 0;
    TTF_GetStringSize(font, text.c_str(), text.size(), &w, &h);
    return float(w) / textScale_;
}

float UiDraw::lineHeight(int size) {
    TTF_Font* font = fontFor(size);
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
    float cx = x;
    for (char c : text) {
        auto it = assets_->layout().fontChars.find(c);
        if (it == assets_->layout().fontChars.end()) {
            if (c == ' ') cx += 8.0f * scale;
            continue;
        }
        const SDL_FRect& src = it->second;
        SDL_FRect dst{cx, y, src.w * scale, src.h * scale};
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
    float w = 0.0f;
    for (char c : text) {
        auto it = assets_->layout().fontChars.find(c);
        if (it != assets_->layout().fontChars.end()) w += it->second.w * scale;
        else if (c == ' ') w += 8.0f * scale;
    }
    return w;
}

float UiDraw::bitmapHeight(const std::string& text, float scale) {
    if (!assets_ || !assets_->fontAtlas() || assets_->layout().fontChars.empty()) {
        return 18.0f * scale;
    }
    float h = 0.0f;
    for (char c : text) {
        auto it = assets_->layout().fontChars.find(c);
        if (it != assets_->layout().fontChars.end()) h = std::max(h, it->second.h * scale);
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
    SDL_FRect shadow{x + 6.0f, y + 8.0f, w, h};
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 125);
    SDL_RenderFillRect(renderer_, &shadow);

    drawGradientRect(x, y, w, h, SDL_Color{22, 33, 52, 248}, SDL_Color{10, 16, 28, 250});

    SDL_FRect outer{x, y, w, h};
    SDL_SetRenderDrawColor(renderer_, border.r, border.g, border.b, border.a);
    SDL_RenderRect(renderer_, &outer);

    SDL_FRect inner{x + 1.0f, y + 1.0f, std::max(1.0f, w - 2.0f), std::max(1.0f, h - 2.0f)};
    SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 28);
    SDL_RenderRect(renderer_, &inner);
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

    drawGradientRect(r.x, r.y, r.w, r.h, top, bottom);
    SDL_SetRenderDrawColor(renderer_, border.r, border.g, border.b, border.a);
    SDL_RenderRect(renderer_, &r);
    SDL_SetRenderDrawColor(renderer_, 255, 255, 255, disabled ? 10 : (hover ? 52 : 28));
    SDL_RenderLine(renderer_, r.x + 1.0f, r.y + 1.0f, r.x + r.w - 1.0f, r.y + 1.0f);

    const float lh = lineHeight(fontSize);
    const float ty = r.y + (r.h - lh) * 0.5f - 0.5f;
    drawText(label, r.x + r.w * 0.5f, ty, fontSize, txt, 1);
}

void UiDraw::drawModernCheckbox(const SDL_FRect& r, const std::string& label, int fontSize,
                                bool checked, bool hover) {
    if (!renderer_) return;
    const float box = std::min(16.0f, std::max(12.0f, float(fontSize) * 1.1f));
    const SDL_FRect b{r.x + 2.0f, r.y + (r.h - box) * 0.5f, box, box};
    SDL_SetRenderDrawColor(renderer_, checked ? 45 : 18, checked ? 118 : 26, checked ? 196 : 40, 255);
    SDL_RenderFillRect(renderer_, &b);
    SDL_SetRenderDrawColor(renderer_, hover ? 140 : 88, hover ? 200 : 132,
                           hover ? 255 : 182, 255);
    SDL_RenderRect(renderer_, &b);

    if (checked) {
        SDL_SetRenderDrawColor(renderer_, 240, 248, 255, 255);
        SDL_RenderLine(renderer_, b.x + box * 0.22f, b.y + box * 0.52f,
                       b.x + box * 0.44f, b.y + box * 0.76f);
        SDL_RenderLine(renderer_, b.x + box * 0.44f, b.y + box * 0.76f,
                       b.x + box * 0.80f, b.y + box * 0.26f);
    }

    const float ty = r.y + (r.h - lineHeight(fontSize)) * 0.5f - 0.5f;
    drawText(label, b.x + box + 8.0f, ty, fontSize,
             hover ? SDL_Color{255, 255, 255, 255} : SDL_Color{212, 224, 240, 255});
}

void UiDraw::drawModernTab(const SDL_FRect& r, const std::string& label, int fontSize,
                           bool active, bool hover) {
    if (!renderer_) return;
    if (active) {
        drawGradientRect(r.x, r.y, r.w, r.h, SDL_Color{45, 96, 162, 255}, SDL_Color{26, 56, 98, 255});
        SDL_SetRenderDrawColor(renderer_, 120, 190, 255, 255);
    } else {
        drawGradientRect(r.x, r.y, r.w, r.h,
                         hover ? SDL_Color{32, 48, 72, 245} : SDL_Color{20, 30, 46, 235},
                         hover ? SDL_Color{22, 34, 52, 245} : SDL_Color{14, 20, 32, 235});
        SDL_SetRenderDrawColor(renderer_, hover ? 96 : 58, hover ? 140 : 82, hover ? 196 : 114, 230);
    }
    SDL_RenderRect(renderer_, &r);
    if (active) {
        SDL_SetRenderDrawColor(renderer_, 130, 210, 255, 255);
        SDL_RenderLine(renderer_, r.x + 2.0f, r.y + r.h - 2.0f, r.x + r.w - 2.0f, r.y + r.h - 2.0f);
    }
    const float ty = r.y + (r.h - lineHeight(fontSize)) * 0.5f - 0.5f;
    drawText(label, r.x + r.w * 0.5f, ty, fontSize,
             active ? SDL_Color{250, 253, 255, 255}
                    : (hover ? SDL_Color{230, 240, 252, 255} : SDL_Color{176, 194, 218, 255}),
             1);
}

void UiDraw::drawModernBadge(const SDL_FRect& r, const std::string& label, int fontSize,
                             SDL_Color fill, SDL_Color border, SDL_Color textColor) {
    if (!renderer_) return;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, fill.r, fill.g, fill.b, fill.a);
    SDL_RenderFillRect(renderer_, &r);
    SDL_SetRenderDrawColor(renderer_, border.r, border.g, border.b, border.a);
    SDL_RenderRect(renderer_, &r);
    const float ty = r.y + (r.h - lineHeight(fontSize)) * 0.5f - 0.5f;
    drawText(label, r.x + r.w * 0.5f, ty, fontSize, textColor, 1);
}
