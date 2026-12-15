#pragma once

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "assets.h"

#include <map>
#include <string>

// Shared typography, bitmap-digit, and modern dark-slate UI rendering helper.
class UiDraw {
public:
    UiDraw() = default;
    ~UiDraw();

    bool init(SDL_Renderer* renderer, const Assets* assets,
              const std::string& fontPath, float textScale = 1.0f);
    void shutdown();

    void setAssets(const Assets* assets) { assets_ = assets; }
    void setBoldFontPath(const std::string& path);
    void setTextScale(float scale);
    float textScale() const { return textScale_; }
    void clearTextCache();

    float snapCoord(float v) const;
    float snapSize(float v, float minPx = 1.0f) const;
    SDL_FRect snapRect(const SDL_FRect& r) const;
    float borderThickness(float logicalPx = 1.0f) const;

    void drawHLine(float x0, float x1, float y, SDL_Color color, float thickness = 1.0f);
    void drawVLine(float x, float y0, float y1, SDL_Color color, float thickness = 1.0f);
    void strokeRect(const SDL_FRect& r, SDL_Color color, float thickness = 1.0f);

    void drawCheckmark(float cx, float cy, float size, SDL_Color color);
    void drawChevron(float cx, float cy, float size, SDL_Color color);
    void drawRadioMark(float cx, float cy, float radius, bool exact,
                       SDL_Color ringColor, SDL_Color dotColor, SDL_Color haloColor);

    SDL_Renderer* renderer() const { return renderer_; }
    const Assets* assets() const { return assets_; }

    TTF_Font* fontFor(int size, bool bold = false);
    bool hasFont() const { return !fontPath_.empty() || !boldFontPath_.empty() || !fonts_.empty(); }

    void drawText(const std::string& text, float x, float y, int size,
                  SDL_Color color, int align = 0, bool bold = false);
    void drawTextShadow(const std::string& text, float x, float y, int size,
                        SDL_Color color, int align = 0);
    void drawTextOutlined(const std::string& text, float x, float y, int size,
                          SDL_Color fill, SDL_Color outline, int align = 0,
                          float outlinePx = 2.0f, float shadowAlpha = 0.35f,
                          bool bold = true);
    float textWidth(const std::string& text, int size, bool bold = false);
    float lineHeight(int size, bool bold = false);
    // Word-wraps text cleanly across multiple lines and returns the bottom Y coordinate.
    float drawWrappedText(const std::string& text, float x, float y, float maxWidth,
                          int size, SDL_Color color, float lineSpacing = 1.35f);

    void drawBitmapText(const std::string& text, float x, float y, float scale, SDL_Color color);
    float bitmapWidth(const std::string& text, float scale);
    float bitmapHeight(const std::string& text, float scale);
    void drawBitmapTextOutlined(const std::string& text, float x, float y, float scale,
                                SDL_Color fill, SDL_Color outline);

    void drawGradientRect(float x, float y, float w, float h, SDL_Color top, SDL_Color bottom);
    void drawBackdropDim(float w, float h, Uint8 alpha = 155);
    void drawCardPanel(float x, float y, float w, float h,
                       SDL_Color border = SDL_Color{76, 122, 182, 235});
    void drawModernButton(const SDL_FRect& r, const std::string& label, int fontSize,
                          bool hover, bool primary = false, bool danger = false,
                          bool disabled = false);
    void drawModernCheckbox(const SDL_FRect& r, const std::string& label, int fontSize,
                            bool checked, bool hover);
    void drawModernTab(const SDL_FRect& r, const std::string& label, int fontSize,
                       bool active, bool hover);
    void drawModernBadge(const SDL_FRect& r, const std::string& label, int fontSize,
                         SDL_Color fill, SDL_Color border, SDL_Color textColor);

private:
    enum class GlyphKind {
        Check,
        Chevron,
        Disc,
        Ring
    };

    SDL_Texture* textTexture(const std::string& text, int size, SDL_Color color, bool bold = false);
    SDL_Texture* glyphTexture(GlyphKind kind, int pxSize, float paramA, float paramB);
    void blitGlyphCentered(SDL_Texture* tex, float cx, float cy, SDL_Color color);

    SDL_Renderer* renderer_ = nullptr;
    const Assets* assets_ = nullptr;
    std::string fontPath_;
    std::string boldFontPath_;
    float textScale_ = 1.0f;
    std::map<int, TTF_Font*> fonts_;
    std::map<int, TTF_Font*> boldFonts_;
    std::map<std::string, SDL_Texture*> textCache_;
    std::map<std::string, SDL_Texture*> glyphCache_;
};
