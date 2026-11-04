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

struct Sprite {
    SDL_FRect src{0, 0, 0, 0};
    bool valid = false;
};

struct SoundData {
    std::vector<float> pcm; // interleaved stereo
    int channels = 0;
    int rate = 0;
};

struct AlsLayout {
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
    int timeX = 72;
    int timeY = 224;
    int timeCaptionX = 18;
    int timeCaptionY = 170;
    int previewCaptionX = 499;
    int previewCaptionY = 14;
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

    bool load(SDL_Renderer* renderer, const std::string& dataDir, std::string* error = nullptr);

    bool hasOriginalArt() const { return originalArt_; }
    const AlsLayout& layout() const { return layout_; }
    SDL_Texture* background() const { return background_.tex; }
    SDL_Texture* ballAtlas() const { return balls_.tex; }
    SDL_Texture* fontAtlas() const { return font_.tex; }
    SDL_Texture* titleTexture() const { return title_.tex; }
    const Texture& backgroundTexture() const { return background_; }
    const Texture& ballTexture() const { return balls_; }
    const Texture& fontTexture() const { return font_; }

    Sprite sprite(const std::string& name) const;
    const SoundData* sound(const std::string& name) const;
    const std::vector<uint8_t>& musicData() const { return musicData_; }

    // UI font is loaded separately by the app from assets/fonts.
    const std::string& dataDir() const { return dataDir_; }

private:
    bool loadOriginal(SDL_Renderer* renderer, const std::string& dataDir);
    void makePlaceholder(SDL_Renderer* renderer);
    void destroy();

    SDL_Renderer* renderer_ = nullptr;
    std::string dataDir_;
    bool originalArt_ = false;
    AlsLayout layout_;
    Texture background_;
    Texture balls_;
    Texture font_;
    Texture title_;
    std::map<std::string, SoundData> sounds_;
    std::vector<uint8_t> musicData_;
};
