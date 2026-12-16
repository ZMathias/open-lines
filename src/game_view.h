#pragma once

#include <SDL3/SDL.h>

#include "assets.h"
#include "platform.h"

enum class ViewKind {
    Baked,
    WideLandscape,
    Portrait
};

struct ViewInputs {
    float screenW = 1273.0f;
    float screenH = 890.0f;
    Insets insets{}; // physical px
    float dp = 1.0f; // physical px per dp
    bool touchUi = false;
    float soundBtnW = 85.0f;
    float soundBtnH = 85.0f;
    float musicBtnW = 85.0f;
    float musicBtnH = 85.0f;
};

/// Responsive canvas geometry computed from the active skin's AlsLayout and
/// current screen metrics. All coordinates are in native graphics-set pixels.
struct GameView {
    ViewKind kind = ViewKind::Baked;
    int canvasW = 578;
    int canvasH = 404;
    float cell = 36.0f;

    SDL_FRect boardRect{0.0f, 0.0f, 0.0f, 0.0f};
    SDL_FRect bezelDst{0.0f, 0.0f, 0.0f, 0.0f};

    SDL_FRect scorePlate{0.0f, 0.0f, 0.0f, 0.0f};
    SDL_FRect timePlate{0.0f, 0.0f, 0.0f, 0.0f};
    SDL_FPoint scoreNum{0.0f, 0.0f};
    SDL_FPoint timeNum{0.0f, 0.0f};
    float scoreTextScale = 0.92f;

    SDL_FPoint scoreCap{0.0f, 0.0f};
    SDL_FPoint timeCap{0.0f, 0.0f};
    SDL_FPoint previewCap{0.0f, 0.0f};
    float captionScale = 1.0f;

    SDL_FPoint titlePos{0.0f, 0.0f};
    float titleScale = 1.0f;

    SDL_FRect previewPlate{0.0f, 0.0f, 0.0f, 0.0f};
    SDL_FPoint previewOrigin{0.0f, 0.0f};
    bool previewVertical = true;
    float previewStep = 39.0f;
    float previewBallScale = 1.0f;

    SDL_FPoint comboPos{0.0f, 0.0f};
    float comboBaseScale = 1.0f;

    SDL_FRect soundBtn{0.0f, 0.0f, 0.0f, 0.0f};
    SDL_FRect musicBtn{0.0f, 0.0f, 0.0f, 0.0f};
    SDL_FRect undoBtn{0.0f, 0.0f, 0.0f, 0.0f};
    SDL_FRect newBtn{0.0f, 0.0f, 0.0f, 0.0f};
    SDL_FRect menuBtn{0.0f, 0.0f, 0.0f, 0.0f};

    SDL_FPoint hintCloud{0.0f, 0.0f};

    SDL_FPoint cellOrigin(int x, int y) const {
        return SDL_FPoint{boardRect.x + float(x) * cell,
                          boardRect.y + float(y) * cell};
    }

    SDL_FPoint cellCenter(int x, int y) const {
        return SDL_FPoint{boardRect.x + (float(x) + 0.5f) * cell,
                          boardRect.y + (float(y) + 0.5f) * cell};
    }

    bool cellAt(float cx, float cy, int& x, int& y) const;
};

GameView computeGameView(const AlsLayout& layout, bool timeBased, const ViewInputs& in);
