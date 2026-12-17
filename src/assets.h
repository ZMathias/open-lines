#pragma once
#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ProceduralAssets {
class ChromeCache;
}

struct Texture {
    SDL_Texture* tex = nullptr;
    int w = 0;
    int h = 0;
};

enum class SpriteSheet {
    None,
    Balls,
    Background, // the full-resolution layout sheet (for captions/buttons)
    Title,
};

struct Sprite {
    SDL_FRect src{0, 0, 0, 0};
    float logicalW = 0.0f;
    float logicalH = 0.0f;
    bool valid = false;
    SpriteSheet sheet = SpriteSheet::None;
};

struct SoundData {
    std::vector<float> pcm; // interleaved stereo
    int channels = 0;
    int rate = 0;
};

// Geometry recovered from the original .als layout scripts. All values are in
// the native pixel space of the selected graphics size (set1/set2/set3).
struct AlsLayout {
    int sizeSet = 1;
    std::string prefix = "set1_";

    int backgroundW = 578;
    int backgroundH = 404;
    int cell = 36;
    int boardX = 153;
    int boardY = 53;
    int previewX = 527;
    int previewY = 85;
    int previewGap = 3;
    int maxPreview = 8;

    int scoreX = 72;
    int scoreY = 139;
    int scoreCaptionX = 25;
    int scoreCaptionY = 90;
    int scoreCaption2000X = 22;
    int scoreCaption2000Y = 84;

    int timeX = 72;
    int timeY = 224;
    int timeCaptionX = 18;
    int timeCaptionY = 170;
    int timeCaption2000X = 14;
    int timeCaption2000Y = 170;
    int timeBewellX = 8;
    int timeBewellY = 200;
    float timeBewellScale = 1.0f;

    int previewCaptionX = 499;
    int previewCaptionY = 14;
    int previewCaption2000X = 491;
    int previewCaption2000Y = 10;

    int undoCaptionX = 0;
    int undoCaptionY = 0;
    int undoCaption2000X = 0;
    int undoCaption2000Y = 0;
    int undoBewellX = 0;
    int undoBewellY = 0;

    int titleX = 3;
    int titleY = 4;
    int title2000X = 3;
    int title2000Y = 4;

    int soundButtonX = 30;
    int soundButtonY = 340;
    int musicButtonX = 70;
    int musicButtonY = 340;

    int ballSfx1OffsetX = -3;
    int ballSfx1OffsetY = -3;
    int hintOfferX = 419;
    int hintOfferY = 24;
    bool selectionGlowBelow = true;
    bool selectionPingPong = true;
    int glowSteps = 15;
    float glowStartScale = 0.80f;
    float glowEndScale = 1.00f;
    int particleSteps = 5;
    float cloudStartScale = 0.40f;
    float cloudEndScale = 0.20f;
    std::string particleFile = "bluestar_set1_particle.tga";
    float sheetScaleX = 1.0f;
    float sheetScaleY = 1.0f;
    float fontScaleX = 1.0f;
    float fontScaleY = 1.0f;

    SDL_Color bgTL{175, 185, 198, 255};
    SDL_Color bgTR{108, 138, 174, 255};
    SDL_Color bgBL{112, 132, 155, 255};
    SDL_Color bgBR{55, 77, 101, 255};

    bool isHdPack() const { return sheetScaleX > 1.15f || sheetScaleY > 1.15f; }

    std::map<std::string, Sprite> sprites;
    std::map<char, SDL_FRect> fontChars;
};

class Assets {
public:
    Assets();
    Assets(const Assets&) = delete;
    Assets& operator=(const Assets&) = delete;
    ~Assets();

    void shutdown();

    // maxWidth/maxHeight are the usable display bounds in native skin pixels.
    // When non-zero the loader prefers the largest graphics set that fits and
    // falls back to set2/set1; zero means "no display limit" (set3 first).
    bool load(SDL_Renderer* renderer, const std::string& dataDir,
              std::string* error = nullptr, int maxWidth = 0, int maxHeight = 0,
              int preferredSet = 0, bool procedural = false, float proceduralScale = 1.0f);

    // Hot-swap between shipped sprite assets and the procedural pipeline
    // without reloading audio, music, or shared hint/tutorial assets.
    bool setProceduralMode(SDL_Renderer* renderer, bool procedural, int preferredSet = 0,
                           int maxWidth = 0, int maxHeight = 0, float proceduralScale = 1.0f);

    // Rebuild procedural textures when display/render scale tier changes.
    bool ensureProceduralScale(SDL_Renderer* renderer, float scale);

    // Reload only set-specific visual textures (preserving sounds, music, and shared UI art).
    bool reloadGraphicsSet(SDL_Renderer* renderer, int preferredSet);

    bool hasOriginalArt() const { return originalArt_; }
    bool isProcedural() const { return proceduralMode_; }
    bool hasStyledArt() const { return originalArt_ || proceduralMode_; }
    ProceduralAssets::ChromeCache* chromeCache() const { return chromeCache_.get(); }
    const AlsLayout& layout() const { return layout_; }
    SDL_Texture* background() const { return background_.tex; }
    SDL_Texture* sheet() const { return sheet_.tex; }
    SDL_Texture* ballAtlas() const { return balls_.tex; }
    SDL_Texture* fontAtlas() const { return font_.tex; }
    SDL_Texture* titleTexture() const { return title_.tex; }
    SDL_Texture* glitzernTexture() const { return glitzern_.tex; }
    const Texture& glitzernTextureSize() const { return glitzern_; }
    SDL_Texture* splash() const { return splash_.tex; }
    SDL_Texture* gameOverArt() const { return gameOver_.tex; }
    const Texture& backgroundTexture() const { return background_; }
    const Texture& ballTexture() const { return balls_; }
    const Texture& fontTexture() const { return font_; }
    const Texture& splashTexture() const { return splash_; }
    const Texture& glowTexture() const { return glow_; }
    const Texture& particleTexture() const { return particle_; }
    const Texture& cloudTexture() const { return cloud_; }
    const Texture* hintImage(const std::string& key) const;
    // Resolve a fallback .als sprite for a hint key when no hints/<key>.* image exists.
    Sprite hintSprite(const std::string& key) const;
    const Texture& tutorialPage(int index) const;
    const Texture& personalArt(int index) const;

    Sprite sprite(const std::string& name) const;
    SDL_Texture* textureFor(const Sprite& s) const;
    const SoundData* sound(const std::string& name) const;
    const std::vector<uint8_t>& musicData() const { return musicData_; }

    // UI font is loaded separately by the app from assets/fonts.
    const std::string& dataDir() const { return dataDir_; }

private:
    bool loadSetVisuals(SDL_Renderer* renderer, const std::string& dataDir,
                        int maxWidth, int maxHeight, int preferredSet);
    bool loadProceduralSet(SDL_Renderer* renderer, int preferredSet,
                           int maxWidth, int maxHeight, float scale);
    bool loadOriginal(SDL_Renderer* renderer, const std::string& dataDir,
                      int maxWidth, int maxHeight, int preferredSet);
    void loadSharedAux(SDL_Renderer* renderer, const std::string& dataDir);
    void makePlaceholder(SDL_Renderer* renderer);
    void destroySetVisuals();
    void destroySharedVisuals();
    void destroy();

    SDL_Renderer* renderer_ = nullptr;
    std::string dataDir_;
    bool originalArt_ = false;
    bool proceduralMode_ = false;
    float proceduralScale_ = 1.0f;
    std::unique_ptr<ProceduralAssets::ChromeCache> chromeCache_;
    AlsLayout layout_;
    Texture background_; // scaled to backgroundW x backgroundH
    Texture sheet_;      // full-resolution layout sheet
    Texture balls_;
    Texture font_;
    Texture title_;
    Texture glitzern_; // additive sparkle for the dissolve animation
    Texture splash_;
    // Runtime 320x119 "Game Over!" banner recovered from TGAMEOVERFORM.
    Texture gameOver_;
    Texture glow_;
    Texture particle_;
    Texture cloud_;
    std::map<std::string, Texture> hintImages_;
    std::array<Texture, 5> tutorialPages_{};
    std::array<Texture, 3> personalArt_{};
    std::map<std::string, SoundData> sounds_;
    std::vector<uint8_t> musicData_;
};
