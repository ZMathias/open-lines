#pragma once
#include <SDL3/SDL.h>

#include <map>
#include <string>
#include <vector>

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

    std::map<std::string, Sprite> sprites;
    std::map<char, SDL_FRect> fontChars;
};

class Assets {
public:
    Assets() = default;
    ~Assets();

    // maxWidth/maxHeight are the usable display bounds in native skin pixels.
    // When non-zero the loader prefers the largest graphics set that fits and
    // falls back to set2/set1; zero means "no display limit" (set3 first).
    bool load(SDL_Renderer* renderer, const std::string& dataDir,
              std::string* error = nullptr, int maxWidth = 0, int maxHeight = 0,
              int preferredSet = 0);

    bool hasOriginalArt() const { return originalArt_; }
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

    Sprite sprite(const std::string& name) const;
    SDL_Texture* textureFor(const Sprite& s) const;
    const SoundData* sound(const std::string& name) const;
    const std::vector<uint8_t>& musicData() const { return musicData_; }

    // UI font is loaded separately by the app from assets/fonts.
    const std::string& dataDir() const { return dataDir_; }

private:
    bool loadOriginal(SDL_Renderer* renderer, const std::string& dataDir,
                      int maxWidth, int maxHeight, int preferredSet);
    void makePlaceholder(SDL_Renderer* renderer);
    void destroy();

    SDL_Renderer* renderer_ = nullptr;
    std::string dataDir_;
    bool originalArt_ = false;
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
    std::map<std::string, SoundData> sounds_;
    std::vector<uint8_t> musicData_;
};
