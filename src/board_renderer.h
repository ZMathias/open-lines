#pragma once

#include <SDL3/SDL.h>

#include "assets.h"
#include "game.h"
#include "game_view.h"
#include "ui_draw.h"
#include "ui_types.h"

#include <random>
#include <vector>

struct BoardViewState {
    int selectedX = -1;
    int selectedY = -1;
    int hoverX = -1;
    int hoverY = -1;
    bool hasHover = false;
    float animTime = 0.0f;
    bool pathPreview = true;
    bool colorblind = false;
    bool reducedMotion = false;
    bool musicOn = true;
    bool sfxOn = true;
    int comboDisplay = 0;
    float comboIn = 1.0f;
    float comboOut = 0.0f;
    bool hasHintOffer = false;
    float hintCloudProgress = 1.0f; // 0..1 pop-in
    float hintCloudIdleTime = 0.0f;
    bool showTouchControls = false;
    int pressedTouchBtn = -1; // 0=undo, 1=new, 2=menu, 3=sound, 4=music
};

// Renders the native-resolution gameplay board, pieces, animations, FX, HUD,
// and hint offer cloud, and exposes canvas-space hitbox queries.
class BoardRenderer {
public:
    BoardRenderer();
    ~BoardRenderer();

    BoardRenderer(const BoardRenderer&) = delete;
    BoardRenderer& operator=(const BoardRenderer&) = delete;

    void init(SDL_Renderer* renderer);
    void shutdown();

    void rebuildSprites(const Assets& assets);
    void resetIdleGlint();
    void tickIdleGlint(float dt, const Game& game, bool reducedMotion, bool hasSelection = false);
    void triggerIdleGlintForTest(int x, int y);

    void render(UiDraw& ui, const Assets& assets, const Game& game,
                const BoardViewState& state, const GameView& view);

    bool cellAt(const GameView& view, float canvasX, float canvasY, int& cx, int& cy) const;
    SDL_FRect hintCloudRect(const Assets& assets, const GameView& view,
                            float hintCloudProgress, float hintCloudIdleTime,
                            bool reducedMotion) const;
    SDL_FRect soundButtonRect(const GameView& view) const;
    SDL_FRect musicButtonRect(const GameView& view) const;

    const SpriteCache& sprites() const { return sprites_; }
    const Sprite* pieceSprite(const Piece& p, float animTime, bool reducedMotion) const;
    bool idleGlintActive() const { return glintActive_; }
    int idleGlintX() const { return glintX_; }
    int idleGlintY() const { return glintY_; }
    float idleGlintTime() const { return glintT_; }

private:
    void drawPiece(UiDraw& ui, const Assets& assets, const Piece& p,
                   float x, float y, float scale, float animTime,
                   bool reducedMotion, bool colorblind) const;
    void drawBoardPiece(UiDraw& ui, const Assets& assets, const Game& game,
                        const BoardViewState& state, const GameView& view,
                        int x, int y, const Piece& p) const;
    void drawDissolveSparkle(const Assets& assets, float cx, float cy, float u) const;
    void drawMovePath(const Assets& assets, const GameView& view,
                      const std::vector<Cell>& path,
                      float animTime, bool reducedMotion) const;
    void drawCellHighlight(const Assets& assets, const GameView& view, int x, int y,
                           SDL_Color color, bool fill) const;
    void drawSelectionGlow(const Assets& assets, const GameView& view,
                           const BoardViewState& state) const;
    void drawIdleGlint(const Assets& assets, const GameView& view, const Game& game) const;
    void drawHud(UiDraw& ui, const Assets& assets, const Game& game,
                 const BoardViewState& state, const GameView& view) const;

    SDL_Renderer* renderer_ = nullptr;
    SpriteCache sprites_{};

    // Idle ball particle glint (TFivepGame::OnTimerTick @ 0x004a1238).
    bool glintActive_ = false;
    int glintX_ = 0;
    int glintY_ = 0;
    float glintT_ = 0.0f;
    float glintAccum_ = 0.0f;
    int particleSteps_ = 5;
    std::mt19937 glintRng_;
};
