#pragma once

#include "assets.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <map>
#include <string>

namespace ProceduralAssets {

struct SynthesizedSet {
    AlsLayout layout;
    Texture background;
    Texture sheet;
    Texture balls;
    Texture font;
    Texture title;
    Texture glitzern;
    Texture glow;
    Texture particle;
    Texture cloud;
    Texture gameOver;
};

// Synthesizes the full Blue Star skin (6x7 ball/special/explosion atlas, empty
// tiles, bitmap digits, title logo, HUD captions, audio buttons, additive VFX,
// hint cloud, and Game Over banner) at `scale` (1.0 .. 4.0) for `sizeSet` (1..3).
bool buildSet(SDL_Renderer* renderer, int sizeSet, float scale, SynthesizedSet& out);

enum class PanelKind {
    Bezel,
    ScorePlate,
    PreviewWell,
    ButtonNormal,
    ButtonHover,
    ButtonPressed,
    ButtonPrimary,
    ButtonDisabled
};

enum class CaptionKind {
    Score,
    NextBallsStacked,
    NextBallsInline,
    TimeLeft,
    TitleStacked,
    TitleInline
};

enum class AudioIconKind {
    SoundOn,
    SoundOff,
    MusicOn,
    MusicOff
};

// Dynamic GPU-texture cache for layout-adaptive procedural UI widgets
// rendered at their exact physical pixel dimensions (eliminating 9-slice
// corner distortion and baked-background seams across phone/tablet layouts).
class ChromeCache {
public:
    ChromeCache() = default;
    ~ChromeCache();

    ChromeCache(const ChromeCache&) = delete;
    ChromeCache& operator=(const ChromeCache&) = delete;

    void clear();

    SDL_Texture* panelTexture(SDL_Renderer* renderer, PanelKind kind, int pxW, int pxH,
                              float radiusPx);
    SDL_Texture* captionTexture(SDL_Renderer* renderer, CaptionKind kind, int pxW, int pxH);
    SDL_Texture* audioButtonTexture(SDL_Renderer* renderer, AudioIconKind kind, int pxSize);

    // Intrinsic logical aspect ratios for layout-adaptive captions/logos.
    static void captionAspectSize(CaptionKind kind, float& outW, float& outH);

private:
    SDL_Texture* insertCached(const std::string& key, SDL_Renderer* renderer,
                              const uint8_t* rgba, int w, int h);

    SDL_Renderer* lastRenderer_ = nullptr;
    std::map<std::string, Texture> cache_;
};

} // namespace ProceduralAssets
