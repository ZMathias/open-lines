#pragma once

#include <SDL3/SDL.h>

#include "assets.h"
#include "audio.h"
#include "board_renderer.h"
#include "dialogs.h"
#include "game.h"
#include "game_view.h"
#include "hints.h"
#include "level.h"
#include "menu_ui.h"
#include "persistence.h"
#include "touch_menu.h"
#include "ui_draw.h"
#include "ui_types.h"
#include "view_metrics.h"

#include <cstdint>
#include <string>
#include <vector>

/// Top-level application controller coordinating SDL3 lifecycle, dual-scale
/// rendering, input routing, audio, persistence, menus, hints, and dialogs.
class App {
public:
    bool init(const std::string& cliData, bool fullscreen, bool mute,
              int cliSize = 0, bool ephemeral = false);
    void shutdown();
    int run();
    int screenshot(const std::string& path, int mode, uint32_t seed, int moves,
                   const std::string& screen);
    int selfTest();
    int rulesTest();
    int layoutTest();

    void setPathDemo(bool v) { pathDemo_ = v; }
    void setMoveDemo(bool v) { moveDemo_ = v; }
    void setMenuPath(const std::vector<int>& path) { pendingMenuPath_ = path; }
    void activateMenuForTest(int id) { pendingMenuAction_ = id; }
    void setCliWindowSize(int w, int h) { cliWinW_ = w; cliWinH_ = h; }
    void setCliScale(float s) { cliScale_ = s; }
    void setCliSeed(uint32_t s) { cliSeed_ = s; }

private:
    void setScreen(Screen next);
    int levelIndexForHandle(int handle) const;
    int effectivePreferredSet() const;
    bool effectiveFullscreen() const;

    void applyAudioSettings();
    void applySettings();
    void saveCurrentSettings();
    void persistState();
    void reloadGpuResources();
    static bool SDLCALL onWatchEvent(void* userdata, SDL_Event* event);
    void updateWindowTitle();
    void refreshDisplayMetrics();
    void applyWindowSize();
    void setGraphicsSize(int set);
    void setGraphicsPipeline(bool procedural);
    void refreshAssetPacks();
    void setAssetPack(int index);

    void startGame(int index);
    void performUndo();
    void toggleSfx();
    void toggleMusic();
    void toggleFullscreen();

    void handleGameEvents();
    void handleDialogAction(const DialogAction& act);
    void activateMenu(int id);
    void handleBoardClick(float cx, float cy);
    void update(float dt);

    void renderOutputSize(int& outW, int& outH) const;
    float uiScale() const;
    int ribbonPixels() const;
    int frameWidth() const;
    int frameHeight() const;
    int logicalWidth() const;
    int logicalHeight() const;
    ViewMetrics currentViewMetrics() const;
    int chooseAutoSet(int availW, int availH, bool useHysteresis) const;
    void syncAutoGraphicsSet(bool useHysteresis);
    void updateFrameMetrics();
    void ensureFrame(int w, int h);
    void ensureGameFrame(int w, int h);
    bool toUiCoords(float wx, float wy, float& ux, float& uy) const;
    bool toBoardCanvasCoords(float wx, float wy, float& cx, float& cy) const;

    MenuCheckState makeMenuCheckState() const;
    DialogViewData makeDialogViewData() const;

    void renderFrame();
    void presentFrame();
    void render();

    void randomMoves(Game& game, int count, uint32_t seed);
    bool setupPathDemo();

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* frame_ = nullptr;
    int frameW_ = 0;
    int frameH_ = 0;
    SDL_Texture* gameFrame_ = nullptr;
    int gameFrameW_ = 0;
    int gameFrameH_ = 0;
    SDL_FRect gameCanvasRect_{0.0f, 0.0f, 0.0f, 0.0f};
    float gameCanvasScale_ = 1.0f;
    GameView view_{};

    bool sdlInitialized_ = false;
    bool ttfInitialized_ = false;
    bool initialized_ = false;
    bool ephemeral_ = false;
    bool eventWatchInstalled_ = false;
    int maxTexSize_ = 0;

    Assets assets_;
    Audio audio_;
    UiDraw ui_;
    UiDraw boardUi_;
    BoardRenderer boardRenderer_;
    MenuBar menuBar_;
    TouchMenu touchMenu_;
    Dialogs dialogs_;
    HintManager hints_;

    std::vector<LevelData> levels_;
    Game game_;
    UserSettings settings_;
    Persistence::HighscoreMap highscores_;
    AllTimeStats allTime_;

    Screen screen_ = Screen::Game;
    Screen dialogReturnScreen_ = Screen::Game;
    int selectedLevel_ = 2;
    int pendingModeSwitch_ = -1;
    CustomLevelConfig pendingCustomConfig_{};
    bool windowFocused_ = true;
    bool windowMinimized_ = false;
    bool deselectOnRelease_ = false;
    bool pendingPersonalLetter_ = false;
    int pendingRank_ = -1;
    uint32_t cliSeed_ = 0;

    int maxDisplayW_ = 0;
    int maxDisplayH_ = 0;
    SDL_DisplayID displayID_ = 0;
    float displayScale_ = 1.0f;
    float pixelDensity_ = 1.0f;
    SDL_Rect usableBounds_{0, 0, 0, 0};
    bool hasUsableBounds_ = false;

    int selectedX_ = -1;
    int selectedY_ = -1;
    int dragSourceX_ = -1;
    int dragSourceY_ = -1;
    bool dragCandidate_ = false;
    bool dragSlopPassed_ = false;
    float dragStartWinX_ = 0.0f;
    float dragStartWinY_ = 0.0f;
    int pressedTouchBtn_ = -1;
    float backToastTimer_ = 0.0f;
    int boardHoverX_ = -1;
    int boardHoverY_ = -1;
    bool hasBoardHover_ = false;
    float uiMouseX_ = -1000.0f;
    float uiMouseY_ = -1000.0f;

    bool gameOverHandled_ = false;
    bool sessionDirty_ = false;
    bool running_ = true;
    bool persistOnExit_ = true;

    float animTime_ = 0.0f;
    int comboDisplay_ = 0;
    float comboIn_ = 1.0f;
    float comboOut_ = 0.0f;

    std::string dataDir_;
    std::vector<AssetPackInfo> assetPacks_;
    int selectedAssetPack_ = -1;
    std::string fontPath_;
    std::string prefPath_;

    // Transient CLI overrides (never persisted to settings.txt).
    bool mute_ = false;
    bool cliFullscreen_ = false;
    int cliSize_ = 0;
    int cliWinW_ = 0;
    int cliWinH_ = 0;
    float cliScale_ = 0.0f;
    bool pathDemo_ = false;
    bool moveDemo_ = false;
    std::vector<int> pendingMenuPath_;
    int pendingMenuAction_ = 0;

    int highscoreMode_ = 2;
    bool highscoreThisMonth_ = false;
    std::string highscoreNotice_;
    int pendingScore_ = 0;
    int pendingMode_ = 2;
};
