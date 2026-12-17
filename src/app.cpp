#include "app.h"
#include "blowfish.h"
#include "platform.h"
#ifdef __ANDROID__
#include "android_assets.h"
#endif

#include <SDL3_ttf/SDL_ttf.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <limits>
#include <random>
#include <sstream>
#include <utility>

bool App::init(const std::string& cliData, bool fullscreen, bool mute,
               int cliSize, bool ephemeral) {
    ephemeral_ = ephemeral;
    persistOnExit_ = !ephemeral;
    initialized_ = false;

    Platform::applyHints();

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }
    sdlInitialized_ = true;

    if (!TTF_Init()) {
        std::fprintf(stderr, "TTF_Init failed: %s\n", SDL_GetError());
        return false;
    }
    ttfInitialized_ = true;

    if (Platform::isAndroid()) {
        window_ = SDL_CreateWindow("Arcade Lines", 0, 0,
                                   SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (!window_) {
            std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
            return false;
        }
        renderer_ = SDL_CreateRenderer(window_, nullptr);
        if (!renderer_) {
            std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
            return false;
        }
        SDL_SetRenderVSync(renderer_, 1);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
#ifdef __ANDROID__
        if (!AndroidAssets::ensureExtracted(renderer_, Platform::assetRoot())) {
            std::fprintf(stderr, "Failed to extract Android assets\n");
            return false;
        }
#endif
    }

    if (renderer_) {
        if (SDL_PropertiesID props = SDL_GetRendererProperties(renderer_)) {
            maxTexSize_ = int(SDL_GetNumberProperty(props, SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 0));
        }
    }

    dataDir_ = Persistence::findDataDir(cliData);
    refreshAssetPacks();

    if (!ephemeral_) {
        prefPath_ = Persistence::defaultPrefDir();
        Persistence::loadSettings(prefPath_, settings_, selectedLevel_);
        Persistence::loadHighscores(prefPath_, highscores_);
        Persistence::loadStatistics(prefPath_, allTime_);
        if (cliData.empty() && !settings_.assetPack.empty()) {
            for (int i = 0; i < int(assetPacks_.size()); ++i) {
                if (assetPacks_[size_t(i)].id == settings_.assetPack) {
                    dataDir_ = assetPacks_[size_t(i)].path;
                    selectedAssetPack_ = i;
                    break;
                }
            }
        } else if (cliData.empty() && Platform::isAndroid()) {
            for (int i = 0; i < int(assetPacks_.size()); ++i) {
                if (assetPacks_[size_t(i)].id == "hd_2x") {
                    dataDir_ = assetPacks_[size_t(i)].path;
                    selectedAssetPack_ = i;
                    break;
                }
            }
        }
    } else {
        prefPath_.clear();
    }
    levels_ = loadLevels(dataDir_);
    if (!levels_.empty()) {
        selectedLevel_ = std::clamp(selectedLevel_, 0, int(levels_.size()) - 1);
    }

    mute_ = mute;
    cliFullscreen_ = fullscreen;
    cliSize_ = (cliSize >= 1 && cliSize <= 3) ? cliSize : 0;

    const int prefSet = effectivePreferredSet();
    if (!Platform::isAndroid()) {
        int defWinW = 1273;
        int defWinH = 890 + MENU_BAR_H;
        if (prefSet == 1) {
            defWinW = 578;
            defWinH = 404 + MENU_BAR_H;
        } else if (prefSet == 2) {
            defWinW = 913;
            defWinH = 638 + MENU_BAR_H;
        }
        const int initWinW = (cliWinW_ > 0 && cliWinH_ > 0) ? cliWinW_ : defWinW;
        const int initWinH = (cliWinW_ > 0 && cliWinH_ > 0) ? cliWinH_ : defWinH;
        window_ = SDL_CreateWindow("Arcade Lines", initWinW, initWinH,
                                   SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (!window_) {
            std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
            return false;
        }
        renderer_ = SDL_CreateRenderer(window_, nullptr);
        if (!renderer_) {
            std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
            return false;
        }
        SDL_SetRenderVSync(renderer_, 1);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        if (SDL_PropertiesID props = SDL_GetRendererProperties(renderer_)) {
            maxTexSize_ = int(SDL_GetNumberProperty(props, SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 0));
        }
        refreshAssetPacks();
    }

    refreshDisplayMetrics();

    const int maxW = (prefSet == 0) ? maxDisplayW_ : 0;
    const int maxH = (prefSet == 0 && maxDisplayH_ > 0)
                         ? std::max(240, maxDisplayH_ - int(std::ceil(float(MENU_BAR_H) * displayScale_)))
                         : 0;
    std::string assetError;
    assets_.load(renderer_, dataDir_, &assetError, maxW, maxH, prefSet,
                 settings_.proceduralGraphics, displayScale_);

    applyAudioSettings();
    if (!ephemeral_) {
        audio_.init(assets_);
    }

    fontPath_ = Persistence::findFont(dataDir_);
    if (!ui_.init(renderer_, &assets_, fontPath_, 1.0f) ||
        !boardUi_.init(renderer_, &assets_, fontPath_, 1.0f)) {
        std::fprintf(stderr, "Could not load UI font. Expected assets/fonts/NotoSans-Regular.ttf\n");
        return false;
    }
    const std::string boldFontPath = Persistence::findBoldFont(dataDir_);
    ui_.setBoldFontPath(boldFontPath);
    boardUi_.setBoldFontPath(boldFontPath);
    boardRenderer_.init(renderer_);
    boardRenderer_.rebuildSprites(assets_);
    hints_.syncFromSettings(settings_);

    if (std::getenv("ARCADELINES_DEBUG_AUDIO")) {
        std::fprintf(stderr,
                     "[audio] settings: music_on=%d music_volume=%.2f sfx_on=%d sfx_volume=%.2f mute=%d\n",
                     settings_.musicOn ? 1 : 0, double(settings_.musicVolume),
                     settings_.sfxOn ? 1 : 0, double(settings_.sfxVolume),
                     mute_ ? 1 : 0);
    }

    applySettings();
    // Seed once at process startup rather than per game (0x00493f84 semantics),
    // using full 256-bit entropy unless a deterministic --seed was requested.
    if (cliSeed_ != 0) {
        game_.setSeed(cliSeed_);
    } else {
        game_.seedRandom();
    }

    if (!levels_.empty()) {
        if (!ephemeral_ && settings_.autosave &&
            Persistence::loadSession(prefPath_, game_, selectedLevel_, levels_, settings_.custom)) {
            selectedLevel_ = std::clamp(selectedLevel_, 0, int(levels_.size()) - 1);
            screen_ = Screen::Confirm;
            dialogReturnScreen_ = Screen::Game;
            sessionDirty_ = false;
            gameOverHandled_ = game_.gameOver();
            comboDisplay_ = game_.combo() > 1 ? game_.combo() : 0;
            comboIn_ = 1.0f;
            comboOut_ = 0.0f;
            dialogs_.openConfirm(
                ConfirmKind::ResumeNotice,
                "Arcade Lines",
                "Welcome back! Your previous game has been restored.");
        } else {
            startGame(selectedLevel_);
        }
        updateWindowTitle();
        applyWindowSize();
        syncAutoGraphicsSet(false);
        updateFrameMetrics();
        ui_.setTextScale(uiScale());
    }
    initialized_ = true;
    if (!ephemeral_) {
        SDL_AddEventWatch(App::onWatchEvent, this);
        eventWatchInstalled_ = true;
    }
    return true;
}

void App::persistState() {
    if (!initialized_ || !persistOnExit_) return;
    if (settings_.autosave && !game_.isBusy() && !game_.moveAnim().active &&
        game_.moves() > 0 && !game_.gameOver()) {
        Persistence::saveSession(prefPath_, game_, selectedLevel_);
    }
    saveCurrentSettings();
    Persistence::saveHighscores(prefPath_, highscores_);
    Persistence::saveStatistics(prefPath_, allTime_);
}

void App::reloadGpuResources() {
    if (!renderer_) return;
    if (gameFrame_) {
        SDL_DestroyTexture(gameFrame_);
        gameFrame_ = nullptr;
    }
    gameFrameW_ = gameFrameH_ = 0;
    if (frame_) {
        SDL_DestroyTexture(frame_);
        frame_ = nullptr;
    }
    frameW_ = frameH_ = 0;

    const int prefSet = effectivePreferredSet();
    const int maxW = (prefSet == 0) ? maxDisplayW_ : 0;
    const int maxH = (prefSet == 0 && maxDisplayH_ > 0)
                         ? std::max(240, maxDisplayH_ - int(std::ceil(float(MENU_BAR_H) * displayScale_)))
                         : 0;
    std::string err;
    assets_.load(renderer_, dataDir_, &err, maxW, maxH, prefSet,
                 settings_.proceduralGraphics, displayScale_);
    boardRenderer_.rebuildSprites(assets_);
    ui_.setAssets(&assets_);
    boardUi_.setAssets(&assets_);
    ui_.clearTextCache();
    boardUi_.clearTextCache();
    updateFrameMetrics();
}

bool SDLCALL App::onWatchEvent(void* userdata, SDL_Event* event) {
    App* self = static_cast<App*>(userdata);
    if (!self || !event) return true;
    switch (event->type) {
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
        self->persistState();
        self->audio_.setPaused(true);
        self->windowMinimized_ = true;
        break;
    case SDL_EVENT_DID_ENTER_BACKGROUND:
        self->windowMinimized_ = true;
        break;
    case SDL_EVENT_WILL_ENTER_FOREGROUND:
        self->windowMinimized_ = false;
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        self->windowMinimized_ = false;
        self->audio_.setPaused(false);
        break;
    case SDL_EVENT_LOW_MEMORY:
        self->persistState();
        break;
    case SDL_EVENT_TERMINATING:
        self->persistState();
        self->running_ = false;
        break;
    default:
        break;
    }
    return true;
}

void App::shutdown() {
    if (eventWatchInstalled_) {
        SDL_RemoveEventWatch(App::onWatchEvent, this);
        eventWatchInstalled_ = false;
    }
    persistState();

    if (window_ && screen_ == Screen::NameEntry) {
        SDL_StopTextInput(window_);
    }

    audio_.shutdown();
    boardRenderer_.shutdown();
    ui_.shutdown();
    boardUi_.shutdown();

    if (gameFrame_) {
        SDL_DestroyTexture(gameFrame_);
        gameFrame_ = nullptr;
    }
    gameFrameW_ = gameFrameH_ = 0;
    if (frame_) {
        SDL_DestroyTexture(frame_);
        frame_ = nullptr;
    }
    frameW_ = frameH_ = 0;

    assets_.shutdown();

    if (renderer_) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    if (ttfInitialized_) {
        TTF_Quit();
        ttfInitialized_ = false;
    }
    if (sdlInitialized_) {
        SDL_Quit();
        sdlInitialized_ = false;
    }
    initialized_ = false;
}

void App::setScreen(Screen next) {
    if (next == Screen::Game && pendingPersonalLetter_) {
        pendingPersonalLetter_ = false;
        next = Screen::PersonalLetter;
    }
    if (screen_ == next) return;
    menuBar_.close();
    touchMenu_.close();
    if (screen_ == Screen::Confirm && next != Screen::Confirm) {
        pendingModeSwitch_ = -1;
    }
    if (screen_ == Screen::NameEntry && window_) {
        SDL_StopTextInput(window_);
    }
    if (screen_ == Screen::Hint && next != Screen::Hint && hints_.openHint().has_value()) {
        hints_.closeOpenHint(false);
    }
    screen_ = next;
    dialogs_.resetScroll();
    dragCandidate_ = false;
    dragSourceX_ = dragSourceY_ = -1;
    deselectOnRelease_ = false;
    if (screen_ != Screen::Game) {
        hasBoardHover_ = false;
        boardHoverX_ = boardHoverY_ = -1;
    }
    if (screen_ == Screen::NameEntry && window_) {
        dialogs_.setMetrics(currentViewMetrics());
        const SDL_FRect ib = dialogs_.nameInputRect(logicalWidth(), logicalHeight());
        const float winPerUi = uiScale() / std::max(0.5f, pixelDensity_);
        SDL_Rect area{
            int(std::floor(ib.x * winPerUi)),
            int(std::floor(ib.y * winPerUi)),
            std::max(1, int(std::ceil(ib.w * winPerUi))),
            std::max(1, int(std::ceil(ib.h * winPerUi)))
        };
        SDL_SetTextInputArea(window_, &area, 0);
        SDL_StartTextInput(window_);
    }
}

int App::levelIndexForHandle(int handle) const {
    for (int i = 0; i < int(levels_.size()); ++i) {
        if (levels_[size_t(i)].handle == handle) return i;
    }
    if (levels_.empty()) return 0;
    return std::clamp(handle, 0, int(levels_.size()) - 1);
}

int App::effectivePreferredSet() const {
    if (cliSize_ >= 1 && cliSize_ <= 3) return cliSize_;
    return std::clamp(settings_.preferredSet, 0, 3);
}

bool App::effectiveFullscreen() const {
    return settings_.fullscreen || cliFullscreen_;
}

void App::applyAudioSettings() {
    audio_.setMusicVolume((!mute_ && settings_.musicOn) ? settings_.musicVolume : 0.0f);
    audio_.setSfxVolume((!mute_ && settings_.sfxOn) ? settings_.sfxVolume : 0.0f);
}

void App::applySettings() {
    applyAudioSettings();
    if (window_ && !Platform::isAndroid()) {
        SDL_SetWindowFullscreen(window_, effectiveFullscreen());
    }
}

void App::saveCurrentSettings() {
    if (!persistOnExit_ || prefPath_.empty()) return;
    hints_.writeToSettings(settings_);
    Persistence::saveSettings(prefPath_, settings_, selectedLevel_);
}

void App::updateWindowTitle() {
    if (!window_) return;
    if (levels_.empty()) {
        SDL_SetWindowTitle(window_, "Arcade Lines");
        return;
    }
    const std::string title = "Arcade Lines - " + levels_[size_t(selectedLevel_)].name;
    SDL_SetWindowTitle(window_, title.c_str());
}

void App::refreshDisplayMetrics() {
    if (!window_) return;
    displayID_ = SDL_GetDisplayForWindow(window_);
    if (!displayID_) displayID_ = SDL_GetPrimaryDisplay();

    float density = SDL_GetWindowPixelDensity(window_);
    if (!(density > 0.0f) || !std::isfinite(density)) density = 1.0f;
    pixelDensity_ = density;

    float scale = 0.0f;
    if (cliScale_ > 0.0f && std::isfinite(cliScale_)) {
        scale = std::clamp(cliScale_, 0.5f, 4.0f);
    } else {
        scale = SDL_GetWindowDisplayScale(window_);
        if (!(scale > 0.0f) || !std::isfinite(scale)) {
            scale = displayID_ ? SDL_GetDisplayContentScale(displayID_) : 0.0f;
        }
        if (!(scale > 0.0f) || !std::isfinite(scale)) {
            scale = pixelDensity_;
        }
    }
    displayScale_ = std::clamp(scale, 0.5f, 4.0f);

    SDL_Rect bounds{0, 0, 0, 0};
    if (displayID_ && SDL_GetDisplayUsableBounds(displayID_, &bounds) &&
        bounds.w > 0 && bounds.h > 0) {
        usableBounds_ = bounds;
        hasUsableBounds_ = true;
        maxDisplayW_ = std::max(320, int(std::lround(float(bounds.w) * pixelDensity_)));
        maxDisplayH_ = std::max(240, int(std::lround(float(bounds.h) * pixelDensity_)));
    } else {
        hasUsableBounds_ = false;
        maxDisplayW_ = 0;
        maxDisplayH_ = 0;
    }
    Platform::updateFromWindow(window_, displayScale_);
    if (std::getenv("ARCADELINES_DEBUG_DISPLAY")) {
        std::fprintf(stderr,
                     "display=%u scale=%.2f density=%.2f usable=%dx%d+%d+%d maxPx=%dx%d\n",
                     unsigned(displayID_), displayScale_, pixelDensity_,
                     bounds.w, bounds.h, bounds.x, bounds.y,
                     maxDisplayW_, maxDisplayH_);
    }
}

void App::applyWindowSize() {
    if (!window_) return;
    if (Platform::isAndroid()) {
        SDL_SyncWindow(window_);
        refreshDisplayMetrics();
        updateFrameMetrics();
        return;
    }
    const float winPerLogical = displayScale_ / std::max(0.5f, pixelDensity_);
    const int minWinW = std::max(320, int(std::lround(480.0f * winPerLogical)));
    const int minWinH = std::max(240, int(std::lround(360.0f * winPerLogical)));

    if (!effectiveFullscreen()) {
        if (cliWinW_ > 0 && cliWinH_ > 0) {
            SDL_SetWindowSize(window_, cliWinW_, cliWinH_);
        } else {
            const int gw = std::max(LW, assets_.layout().backgroundW);
            const int gh = std::max(LH, assets_.layout().backgroundH);
            const float ribbonWin = std::ceil(float(MENU_BAR_H) * winPerLogical - 1e-4f);
            float canvasW = float(gw) * winPerLogical;
            float canvasH = float(gh) * winPerLogical;

            if (hasUsableBounds_) {
                const float maxWinW = std::max(320.0f, std::floor(float(usableBounds_.w) * 0.94f));
                const float maxWinH = std::max(240.0f, std::floor(float(usableBounds_.h) * 0.94f));
                const float maxCanvasH = std::max(160.0f, maxWinH - ribbonWin);
                const float fit = std::min(1.0f, std::min(maxWinW / canvasW, maxCanvasH / canvasH));
                canvasW = std::round(canvasW * fit);
                canvasH = std::round(canvasH * fit);
                const int targetW = std::max(320, int(std::lround(canvasW)));
                const int targetH = std::max(240, int(std::lround(canvasH + ribbonWin)));
                SDL_SetWindowSize(window_, targetW, targetH);
                const int posX = usableBounds_.x + std::max(0, (usableBounds_.w - targetW) / 2);
                const int posY = usableBounds_.y + std::max(0, (usableBounds_.h - targetH) / 2);
                SDL_SetWindowPosition(window_, posX, posY);
            } else {
                const int targetW = std::max(320, int(std::lround(canvasW)));
                const int targetH = std::max(240, int(std::lround(canvasH + ribbonWin)));
                SDL_SetWindowSize(window_, targetW, targetH);
                SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
            }
        }
    }
    SDL_SyncWindow(window_);
    refreshDisplayMetrics();
    int curW = 0;
    int curH = 0;
    SDL_GetWindowSize(window_, &curW, &curH);
    const int effMinW = (curW > 0) ? std::min(minWinW, curW) : minWinW;
    const int effMinH = (curH > 0) ? std::min(minWinH, curH) : minWinH;
    SDL_SetWindowMinimumSize(window_, std::max(320, effMinW), std::max(240, effMinH));
    updateFrameMetrics();
}

void App::setGraphicsSize(int set) {
    set = std::clamp(set, 0, 3);
    cliSize_ = 0;
    const bool samePref = (settings_.preferredSet == set);
    settings_.preferredSet = set;

    int targetSet = set;
    if (set == 0) {
        const int availW = hasUsableBounds_
                               ? int(std::floor(float(usableBounds_.w) * 0.94f * pixelDensity_))
                               : (maxDisplayW_ > 0 ? maxDisplayW_ : 1920);
        const int availH = hasUsableBounds_
                               ? std::max(240, int(std::floor(float(usableBounds_.h) * 0.86f * pixelDensity_)) -
                                                   int(std::ceil(float(MENU_BAR_H) * displayScale_)))
                               : (maxDisplayH_ > 0 ? maxDisplayH_ : 1080);
        targetSet = chooseAutoSet(availW, availH, false);
    }

    if (samePref && set != 0 && assets_.layout().sizeSet == set) {
        saveCurrentSettings();
        return;
    }

    if (assets_.hasOriginalArt() || assets_.isProcedural()) {
        if (assets_.reloadGraphicsSet(renderer_, targetSet)) {
            boardRenderer_.rebuildSprites(assets_);
            ui_.setAssets(&assets_);
            boardUi_.setAssets(&assets_);
        }
    } else {
        const int maxW = (set == 0) ? maxDisplayW_ : 0;
        const int maxH = (set == 0) ? maxDisplayH_ : 0;
        audio_.shutdown();
        std::string err;
        assets_.load(renderer_, dataDir_, &err, maxW, maxH, set,
                     settings_.proceduralGraphics, displayScale_);
        boardRenderer_.rebuildSprites(assets_);
        ui_.setAssets(&assets_);
        boardUi_.setAssets(&assets_);
        if (!ephemeral_) {
            audio_.init(assets_);
        }
        applySettings();
    }
    applyWindowSize();
    syncAutoGraphicsSet(false);
    saveCurrentSettings();
}

void App::setGraphicsPipeline(bool procedural) {
    if (settings_.proceduralGraphics == procedural && assets_.isProcedural() == procedural) {
        saveCurrentSettings();
        return;
    }
    settings_.proceduralGraphics = procedural;
    const int prefSet = effectivePreferredSet();
    const int maxW = (prefSet == 0) ? maxDisplayW_ : 0;
    const int maxH = (prefSet == 0 && maxDisplayH_ > 0)
                         ? std::max(240, maxDisplayH_ - int(std::ceil(float(MENU_BAR_H) * displayScale_)))
                         : 0;
    const float targetScale = std::clamp(std::max(displayScale_, gameCanvasScale_), 1.0f, 3.0f);
    assets_.setProceduralMode(renderer_, procedural, prefSet, maxW, maxH, targetScale);
    boardRenderer_.rebuildSprites(assets_);
    ui_.setAssets(&assets_);
    boardUi_.setAssets(&assets_);
    applyWindowSize();
    syncAutoGraphicsSet(false);
    updateFrameMetrics();
    saveCurrentSettings();
}

void App::refreshAssetPacks() {
    namespace fs = std::filesystem;
    assetPacks_ = Persistence::discoverAssetPacks(dataDir_);
    if (maxTexSize_ > 0 && maxTexSize_ < 5092) {
        assetPacks_.erase(
            std::remove_if(assetPacks_.begin(), assetPacks_.end(),
                           [](const AssetPackInfo& p) { return p.id == "hd_4x"; }),
            assetPacks_.end());
    }
    selectedAssetPack_ = -1;
    if (dataDir_.empty() || assetPacks_.empty()) return;

    std::error_code ec;
    const fs::path curCanon = fs::weakly_canonical(fs::path(dataDir_), ec);
    const std::string curKey = (!ec ? curCanon : fs::path(dataDir_).lexically_normal()).string();
    for (int i = 0; i < int(assetPacks_.size()); ++i) {
        std::error_code pec;
        const fs::path pCanon = fs::weakly_canonical(fs::path(assetPacks_[size_t(i)].path), pec);
        const std::string pKey = (!pec ? pCanon : fs::path(assetPacks_[size_t(i)].path).lexically_normal()).string();
        if (pKey == curKey) {
            selectedAssetPack_ = i;
            return;
        }
    }
}

void App::setAssetPack(int index) {
    if (index < 0 || index >= int(assetPacks_.size())) return;
    const AssetPackInfo chosen = assetPacks_[size_t(index)];
    if (selectedAssetPack_ == index && !chosen.path.empty()) {
        settings_.assetPack = chosen.id;
        saveCurrentSettings();
        return;
    }

    const int prefSet = effectivePreferredSet();
    const int maxW = (prefSet == 0) ? maxDisplayW_ : 0;
    const int maxH = (prefSet == 0 && maxDisplayH_ > 0)
                         ? std::max(240, maxDisplayH_ - int(std::ceil(float(MENU_BAR_H) * displayScale_)))
                         : 0;

    audio_.shutdown();
    dataDir_ = chosen.path;
    settings_.assetPack = chosen.id;
    settings_.proceduralGraphics = false;
    refreshAssetPacks();

    std::string err;
    assets_.load(renderer_, dataDir_, &err, maxW, maxH, prefSet, false, displayScale_);
    boardRenderer_.rebuildSprites(assets_);
    ui_.setAssets(&assets_);
    boardUi_.setAssets(&assets_);
    if (!ephemeral_) {
        audio_.init(assets_);
    }
    applySettings();
    applyWindowSize();
    syncAutoGraphicsSet(false);
    updateFrameMetrics();
    saveCurrentSettings();
}

void App::startGame(int index) {
    if (levels_.empty()) return;
    if (persistOnExit_) {
        Persistence::clearSession(prefPath_);
    }
    sessionDirty_ = false;
    selectedLevel_ = std::clamp(index, 0, int(levels_.size()) - 1);

    LevelData cfg = levels_[size_t(selectedLevel_)];
    if (cfg.handle == 6) {
        cfg = settings_.custom.toLevelData(cfg);
    }
    game_.start(cfg);

    hints_.resetForNewSession();
    for (PieceKind k : game_.drainQueuedSpecials()) {
        hints_.offerForPiece(k);
    }

    comboDisplay_ = 0;
    comboIn_ = 1.0f;
    comboOut_ = 0.0f;
    selectedX_ = selectedY_ = -1;
    dragCandidate_ = false;
    dragSourceX_ = dragSourceY_ = -1;
    deselectOnRelease_ = false;
    gameOverHandled_ = false;
    pendingScore_ = 0;
    pendingRank_ = -1;
    pendingPersonalLetter_ = false;
    pendingModeSwitch_ = -1;
    dialogReturnScreen_ = Screen::Game;
    pendingMode_ = cfg.handle;
    boardRenderer_.resetIdleGlint();

    menuBar_.close();
    touchMenu_.close();
    setScreen(Screen::Game);
    updateWindowTitle();
}

void App::performUndo() {
    if (screen_ != Screen::Game || game_.gameOver() || game_.isBusy() || game_.moveAnim().active) {
        audio_.play("error", 0.4f);
        return;
    }
    if (game_.undo()) {
        audio_.play("plop_away", 0.85f);
        selectedX_ = selectedY_ = -1;
        dragCandidate_ = false;
        deselectOnRelease_ = false;
        boardRenderer_.resetIdleGlint();
        comboDisplay_ = game_.combo() > 1 ? game_.combo() : 0;
        comboIn_ = 1.0f;
        comboOut_ = 0.0f;
        sessionDirty_ = true;
        if (persistOnExit_ && settings_.autosave) {
            Persistence::saveSession(prefPath_, game_, selectedLevel_);
            sessionDirty_ = false;
        }
    } else {
        audio_.play("error", 0.4f);
    }
}

void App::toggleSfx() {
    mute_ = false;
    settings_.sfxOn = !settings_.sfxOn;
    if (settings_.sfxOn && settings_.sfxVolume <= 0.001f) {
        settings_.sfxVolume = 0.70f;
    }
    applyAudioSettings();
    saveCurrentSettings();
}

void App::toggleMusic() {
    mute_ = false;
    settings_.musicOn = !settings_.musicOn;
    if (settings_.musicOn && settings_.musicVolume <= 0.001f) {
        settings_.musicVolume = 0.40f;
    }
    applyAudioSettings();
    saveCurrentSettings();
}

void App::toggleFullscreen() {
    if (Platform::isAndroid()) return;
    settings_.fullscreen = !effectiveFullscreen();
    cliFullscreen_ = false;
    applySettings();
    applyWindowSize();
    saveCurrentSettings();
}

void App::handleGameEvents() {
    const std::vector<Game::Event> events = game_.takeEvents();
    if (!events.empty()) sessionDirty_ = true;

    for (Game::Event e : events) {
        switch (e) {
        case Game::Event::Move:
            audio_.play("move", 0.65f);
            break;
        case Game::Event::Spawn:
            audio_.play("plop", 0.75f);
            break;
        case Game::Event::Clear:
            audio_.play("plop_away", 0.95f);
            break;
        case Game::Event::Explosion:
            audio_.play("explode", 0.95f);
            break;
        case Game::Event::Combo:
            audio_.play("combo", 0.95f);
            if (game_.combo() > 1) {
                comboDisplay_ = game_.combo();
                comboIn_ = 0.0f;
                comboOut_ = 0.0f;
            }
            if (game_.combo() == 2) {
                hints_.offer(HintId::Combo);
            }
            break;
        case Game::Event::Propeller:
            audio_.play("fan", 0.85f);
            break;
        case Game::Event::Magnet:
            audio_.play("fan", 0.72f);
            break;
        case Game::Event::Hourglass:
            audio_.play("hourglass", 0.85f);
            break;
        case Game::Event::PaintBucket:
            audio_.play("splash", 0.85f);
            break;
        case Game::Event::Invalid:
            audio_.play("error", 0.4f);
            hints_.offer(HintId::InvalidMove);
            break;
        case Game::Event::TimeoutWarning:
            audio_.play("timeout", 0.85f);
            break;
        case Game::Event::GameOver:
            if (!gameOverHandled_) {
                gameOverHandled_ = true;
                if (persistOnExit_) {
                    Persistence::clearSession(prefPath_);
                }
                Persistence::recordAllTimeStatistics(allTime_, game_);
                if (persistOnExit_) {
                    Persistence::saveStatistics(prefPath_, allTime_);
                }
                const int modeHandle = game_.level().handle;
                pendingRank_ = -1;
                if (Persistence::qualifiesForTop10(highscores_, modeHandle, game_.score())) {
                    pendingScore_ = game_.score();
                    pendingMode_ = modeHandle;
                    const std::string initialName = settings_.lastPlayerName.empty()
                        ? Persistence::defaultPlayerName()
                        : settings_.lastPlayerName;
                    dialogs_.beginNameEntry(initialName);
                    setScreen(Screen::NameEntry);
                } else {
                    pendingScore_ = 0;
                    pendingMode_ = modeHandle;
                    setScreen(Screen::GameOver);
                }
            }
            break;
        }
    }

    for (PieceKind k : game_.drainQueuedSpecials()) {
        hints_.offerForPiece(k);
    }

    // PersonalLetter 600-point Easter Egg (0x004a2a7c): unlock & persist immediately,
    // deferring display until board animations / GameOver flow complete.
    if (!settings_.personalLetterShown && game_.score() >= 600) {
        settings_.personalLetterShown = true;
        pendingPersonalLetter_ = true;
        saveCurrentSettings();
    }

    if (sessionDirty_ && !game_.isBusy() && !game_.moveAnim().active) {
        if (persistOnExit_ && settings_.autosave && !game_.gameOver()) {
            Persistence::saveSession(prefPath_, game_, selectedLevel_);
        }
        sessionDirty_ = false;
    }
}

void App::handleDialogAction(const DialogAction& act) {
    switch (act.type) {
    case DialogActionType::None:
        break;
    case DialogActionType::CloseToGame: {
        pendingScore_ = 0;
        pendingRank_ = -1;
        if (screen_ == Screen::Highscores || screen_ == Screen::Statistics) {
            const Screen ret = dialogReturnScreen_;
            dialogReturnScreen_ = Screen::Game;
            setScreen(ret);
        } else {
            dialogReturnScreen_ = Screen::Game;
            setScreen(Screen::Game);
        }
        break;
    }
    case DialogActionType::NewGame:
        startGame(selectedLevel_);
        break;
    case DialogActionType::OpenScreen:
        if (act.targetScreen == Screen::Highscores || act.targetScreen == Screen::Statistics) {
            dialogReturnScreen_ = (screen_ == Screen::GameOver) ? Screen::GameOver : Screen::Game;
        } else {
            dialogReturnScreen_ = Screen::Game;
        }
        if (act.targetScreen == Screen::Highscores) {
            highscoreMode_ = act.intParam;
            pendingRank_ = -1;
            highscoreNotice_.clear();
        }
        setScreen(act.targetScreen);
        break;
    case DialogActionType::SwitchHighscoreMode:
        highscoreMode_ = std::clamp(act.intParam, 0, 7);
        pendingRank_ = -1;
        highscoreNotice_.clear();
        break;
    case DialogActionType::ToggleHighscoresMonth:
        highscoreThisMonth_ = act.boolParam;
        break;
    case DialogActionType::ResetHighscoresRequest:
        dialogs_.openConfirm(
            ConfirmKind::ResetHighscores,
            "Reset Highscores",
            "Do you really want to erase all local highscores?");
        setScreen(Screen::Confirm);
        break;
    case DialogActionType::ResetStatsRequest:
        dialogs_.openConfirm(
            ConfirmKind::ResetStats,
            "Reset Statistics",
            "Do you really want to reset all all-time statistics?");
        setScreen(Screen::Confirm);
        break;
    case DialogActionType::ApplyCustomMode:
        pendingCustomConfig_ = act.customConfig;
        pendingCustomConfig_.clamp();
        if (game_.moves() > 0 && !game_.gameOver()) {
            dialogs_.openConfirm(
                ConfirmKind::CustomApply,
                "Apply Custom Mode",
                "Restart the current game with your updated custom settings?");
            setScreen(Screen::Confirm);
        } else {
            settings_.custom = pendingCustomConfig_;
            selectedLevel_ = levelIndexForHandle(6);
            saveCurrentSettings();
            startGame(selectedLevel_);
        }
        break;
    case DialogActionType::ConfirmAccepted:
        switch (act.confirmKind) {
        case ConfirmKind::ResumeNotice:
            setScreen(Screen::Game);
            break;
        case ConfirmKind::ModeSwitch:
            if (pendingModeSwitch_ >= 0) {
                selectedLevel_ = levelIndexForHandle(pendingModeSwitch_);
                pendingModeSwitch_ = -1;
                saveCurrentSettings();
                startGame(selectedLevel_);
            } else {
                setScreen(Screen::Game);
            }
            break;
        case ConfirmKind::CustomApply:
            settings_.custom = pendingCustomConfig_;
            settings_.custom.clamp();
            selectedLevel_ = levelIndexForHandle(6);
            saveCurrentSettings();
            startGame(selectedLevel_);
            break;
        case ConfirmKind::ResetHighscores:
            if (persistOnExit_) {
                Persistence::resetHighscores(prefPath_, highscores_);
            } else {
                highscores_.clear();
            }
            pendingRank_ = -1;
            highscoreNotice_ = "All local highscores have been erased.";
            setScreen(Screen::Highscores);
            break;
        case ConfirmKind::ResetStats:
            if (persistOnExit_) {
                Persistence::resetAllTimeStatistics(prefPath_, allTime_);
            } else {
                allTime_ = AllTimeStats{};
            }
            setScreen(Screen::Statistics);
            break;
        case ConfirmKind::None:
            setScreen(Screen::Game);
            break;
        }
        break;
    case DialogActionType::ConfirmCancelled:
        switch (act.confirmKind) {
        case ConfirmKind::ModeSwitch:
            pendingModeSwitch_ = -1;
            setScreen(Screen::Game);
            break;
        case ConfirmKind::CustomApply:
            dialogs_.beginCustomMode(pendingCustomConfig_);
            setScreen(Screen::CustomMode);
            break;
        case ConfirmKind::ResetHighscores:
            setScreen(Screen::Highscores);
            break;
        case ConfirmKind::ResetStats:
            setScreen(Screen::Statistics);
            break;
        case ConfirmKind::ResumeNotice:
        case ConfirmKind::None:
            setScreen(Screen::Game);
            break;
        }
        break;
    case DialogActionType::HintDismissed:
        hints_.setDontShowAgain(act.boolParam);
        hints_.closeOpenHint(act.boolParam);
        hints_.writeToSettings(settings_);
        saveCurrentSettings();
        setScreen(Screen::Game);
        break;
    case DialogActionType::SubmitHighscoreName: {
        settings_.lastPlayerName = act.textParam;
        const int rank = Persistence::insertHighscore(
            highscores_, pendingMode_, act.textParam, pendingScore_,
            Persistence::currentDate());
        if (persistOnExit_) {
            saveCurrentSettings();
            Persistence::saveHighscores(prefPath_, highscores_);
        }
        highscoreMode_ = pendingMode_;
        pendingRank_ = rank;
        dialogReturnScreen_ = Screen::GameOver;
        if (rank >= 0) {
            highscoreNotice_ = "New #" + std::to_string(rank + 1) +
                               " highscore saved for " + act.textParam + "!";
        } else {
            highscoreNotice_.clear();
        }
        setScreen(Screen::Highscores);
        break;
    }
    case DialogActionType::SkipHighscoreName:
        pendingScore_ = 0;
        setScreen(Screen::GameOver);
        break;
    }
}

void App::activateMenu(int id) {
    if (id == MenuNewGame) {
        startGame(selectedLevel_);
        return;
    }
    if (id == MenuUndo) {
        performUndo();
        return;
    }
    if (id == MenuResumeOnStartup) {
        settings_.autosave = !settings_.autosave;
        if (settings_.autosave) {
            if (persistOnExit_ && !game_.isBusy() && !game_.moveAnim().active &&
                game_.moves() > 0 && !game_.gameOver()) {
                Persistence::saveSession(prefPath_, game_, selectedLevel_);
            }
        } else if (persistOnExit_) {
            Persistence::clearSession(prefPath_);
        }
        saveCurrentSettings();
        return;
    }
    if (id == MenuStatistics) {
        dialogReturnScreen_ = (screen_ == Screen::GameOver) ? Screen::GameOver : Screen::Game;
        setScreen(Screen::Statistics);
        return;
    }
    if (id == MenuHighscores) {
        dialogReturnScreen_ = (screen_ == Screen::GameOver) ? Screen::GameOver : Screen::Game;
        highscoreMode_ = game_.level().handle;
        pendingScore_ = 0;
        pendingRank_ = -1;
        highscoreNotice_.clear();
        setScreen(Screen::Highscores);
        return;
    }
    if (id == MenuQuit) {
        running_ = false;
        return;
    }
    if (id >= MenuModeBase && id <= MenuModeBase + 7) {
        const int targetMode = modeForMenuIndex(id - MenuModeBase);
        const int currentMode = levels_.empty() ? selectedLevel_
                                                : levels_[size_t(selectedLevel_)].handle;
        if (game_.moves() > 0 && !game_.gameOver() && targetMode != currentMode) {
            pendingModeSwitch_ = targetMode;
            dialogs_.openConfirm(
                ConfirmKind::ModeSwitch,
                "Change Game Mode",
                "The current game will be restarted in " + modeName(targetMode) +
                    " mode. Do you want to continue?");
            setScreen(Screen::Confirm);
        } else if (targetMode != currentMode || game_.moves() == 0 || game_.gameOver()) {
            selectedLevel_ = levelIndexForHandle(targetMode);
            saveCurrentSettings();
            startGame(selectedLevel_);
        }
        return;
    }
    if (id == MenuAdjustCustom) {
        dialogs_.beginCustomMode(settings_.custom);
        setScreen(Screen::CustomMode);
        return;
    }
    if (id == MenuShowHints) {
        settings_.showHints = !settings_.showHints;
        hints_.setEnabled(settings_.showHints);
        saveCurrentSettings();
        return;
    }
    if (id == MenuSizeAuto) { setGraphicsSize(0); return; }
    if (id == MenuSize1) { setGraphicsSize(1); return; }
    if (id == MenuSize2) { setGraphicsSize(2); return; }
    if (id == MenuSize3) { setGraphicsSize(3); return; }
    if (id == MenuPipelineAssets) { setGraphicsPipeline(false); return; }
    if (id == MenuPipelineProcedural) { setGraphicsPipeline(true); return; }
    if (id >= MenuAssetPackBase && id <= MenuAssetPackMax) {
        setAssetPack(id - MenuAssetPackBase);
        return;
    }
    if (id == MenuFullscreen) { toggleFullscreen(); return; }
    if (id == MenuPathPreview) {
        settings_.pathPreview = !settings_.pathPreview;
        saveCurrentSettings();
        return;
    }
    if (id == MenuColorblind) {
        settings_.colorblind = !settings_.colorblind;
        saveCurrentSettings();
        return;
    }
    if (id == MenuReducedMotion) {
        settings_.reducedMotion = !settings_.reducedMotion;
        saveCurrentSettings();
        return;
    }
    if (id == MenuSfxToggle) { toggleSfx(); return; }
    if (id == MenuMusicToggle) { toggleMusic(); return; }
    if (id >= MenuMusicPctBase && id <= MenuMusicPctBase + 100) {
        const int pct = std::clamp(id - MenuMusicPctBase, 0, 100);
        settings_.musicVolume = float(pct) / 100.0f;
        settings_.musicOn = pct > 0;
        if (pct > 0) mute_ = false;
        applyAudioSettings();
        saveCurrentSettings();
        return;
    }
    if (id >= MenuSfxPctBase && id <= MenuSfxPctBase + 100) {
        const int pct = std::clamp(id - MenuSfxPctBase, 0, 100);
        settings_.sfxVolume = float(pct) / 100.0f;
        settings_.sfxOn = pct > 0;
        if (pct > 0) mute_ = false;
        applyAudioSettings();
        saveCurrentSettings();
        return;
    }
    if (id == MenuHowToPlay) {
        dialogs_.setTutorialPage(0);
        setScreen(Screen::Tutorial);
        return;
    }
    if (id == MenuStrategyHints) { setScreen(Screen::StrategyHints); return; }
    if (id == MenuDetailedRules) { setScreen(Screen::DetailedRules); return; }
    if (id == MenuPersonalLetter) {
        if (settings_.personalLetterShown || game_.score() >= 600) {
            setScreen(Screen::PersonalLetter);
        }
        return;
    }
    if (id == MenuAbout) { setScreen(Screen::About); return; }
}

void App::handleBoardClick(float cx, float cy) {
    if (screen_ != Screen::Game || game_.gameOver() || game_.isBusy() || game_.moveAnim().active) {
        return;
    }

    int bx = -1;
    int by = -1;
    if (!boardRenderer_.cellAt(view_, cx, cy, bx, by)) {
        selectedX_ = selectedY_ = -1;
        return;
    }

    if (selectedX_ >= 0 && selectedY_ >= 0) {
        if (selectedX_ == bx && selectedY_ == by) {
            selectedX_ = selectedY_ = -1;
            return;
        }
        if (game_.canMove(selectedX_, selectedY_, bx, by)) {
            const bool ok = game_.move(selectedX_, selectedY_, bx, by);
            selectedX_ = selectedY_ = -1;
            if (ok) {
                hints_.recordClickMove();
                handleGameEvents();
            }
            return;
        }
        if (game_.at(bx, by).empty()) {
            audio_.play("error", 0.4f);
            hints_.offer(HintId::InvalidMove);
            return;
        }
    }

    const Piece& p = game_.at(bx, by);
    if (p.movable()) {
        selectedX_ = bx;
        selectedY_ = by;
    } else {
        selectedX_ = selectedY_ = -1;
        audio_.play("error", 0.3f);
    }
}

void App::update(float dt) {
    animTime_ += dt;

    const int combo = game_.combo();
    if (combo > 1) {
        if (combo != comboDisplay_) {
            comboDisplay_ = combo;
            comboIn_ = 0.0f;
            comboOut_ = 0.0f;
        }
        comboOut_ = 0.0f;
        comboIn_ = std::min(1.0f, comboIn_ + dt / 0.28f);
    } else if (comboDisplay_ > 0) {
        comboOut_ = std::min(1.0f, comboOut_ + dt / 0.18f);
        if (comboOut_ >= 1.0f) {
            comboDisplay_ = 0;
            comboIn_ = 1.0f;
            comboOut_ = 0.0f;
        }
    }

    if (backToastTimer_ > 0.0f) {
        backToastTimer_ = std::max(0.0f, backToastTimer_ - dt);
    }

    const bool paused = menuBar_.isOpen() || touchMenu_.isOpen() ||
                        !windowFocused_ || windowMinimized_;
    if (screen_ == Screen::Game && !paused) {
        if (!game_.gameOver()) {
            game_.tick(dt);
            handleGameEvents();
            boardRenderer_.tickIdleGlint(dt, game_, settings_.reducedMotion, selectedX_ >= 0);
        } else {
            game_.updateAnimations(dt);
        }
        hints_.update(dt);

        if (pendingPersonalLetter_ && !game_.isBusy() && !game_.moveAnim().active) {
            pendingPersonalLetter_ = false;
            setScreen(Screen::PersonalLetter);
        }
    }
}

void App::renderOutputSize(int& outW, int& outH) const {
    outW = 0;
    outH = 0;
    if (renderer_ && SDL_GetRenderTarget(renderer_) == nullptr) {
        SDL_GetRenderOutputSize(renderer_, &outW, &outH);
    }
    if ((outW <= 0 || outH <= 0) && window_) {
        SDL_GetWindowSizeInPixels(window_, &outW, &outH);
    }
}

float App::uiScale() const {
    int outW = 0;
    int outH = 0;
    renderOutputSize(outW, outH);
    const float sysScale = (displayScale_ > 0.0f) ? displayScale_ : 1.0f;
    if (Platform::isTouchUi()) {
        return std::clamp(sysScale, 1.0f, 4.0f);
    }
    if (outW <= 0 || outH <= 0) return std::clamp(sysScale, 0.65f, 3.0f);

    // Honor the OS/system display scale, with a gentle readability floor
    // only on very large unscaled displays (e.g. 4K at 100% OS scaling).
    const float largeDisplayFloor = std::min(float(outW) / 2400.0f, float(outH) / 1350.0f);
    float s = std::max(sysScale, largeDisplayFloor);

    // Adapt downward smoothly on compact windows so the menu ribbon
    // and modal dialogs retain at least 576x434 logical space without clipping.
    const float fitCap = std::min(float(outW) / 576.0f, float(outH) / 434.0f);
    if (fitCap < s) {
        s = fitCap;
    }
    return std::clamp(s, 0.60f, 3.0f);
}

int App::ribbonPixels() const {
    if (Platform::isTouchUi()) return 0;
    return std::max(1, int(std::ceil(float(MENU_BAR_H) * uiScale() - 1e-4f)));
}

int App::frameWidth() const {
    int outW = 0;
    int outH = 0;
    renderOutputSize(outW, outH);
    if (outW > 0) return outW;
    return std::max(1, assets_.layout().backgroundW);
}

int App::frameHeight() const {
    int outW = 0;
    int outH = 0;
    renderOutputSize(outW, outH);
    if (outH > 0) return outH;
    return ribbonPixels() + std::max(1, assets_.layout().backgroundH);
}

int App::logicalWidth() const {
    const float us = uiScale();
    return std::max(320, int(std::ceil(float(frameWidth()) / us - 1e-4f)));
}

int App::logicalHeight() const {
    const float us = uiScale();
    return std::max(240, int(std::ceil(float(frameHeight()) / us - 1e-4f)));
}

ViewMetrics App::currentViewMetrics() const {
    const Insets insets = Platform::isTouchUi() ? Platform::safeInsets(window_) : Insets{};
    return computeViewMetrics(frameWidth(), frameHeight(), uiScale(),
                              insets, Platform::isTouchUi());
}

int App::chooseAutoSet(int availW, int availH, bool useHysteresis) const {
    const int cur = assets_.layout().sizeSet;
    if (Platform::isTouchUi()) {
        const float screenCell = (availH > availW)
                                     ? (float(availW) * 0.90f / 9.0f)
                                     : (float(availH) * 0.81f / 9.0f);
        if (!useHysteresis || cur < 1 || cur > 3) {
            if (screenCell <= 40.0f) return 1;
            if (screenCell <= 63.0f) return 2;
            return 3;
        }
        if (cur == 1) {
            if (screenCell <= 43.0f) return 1;
            return (screenCell <= 66.0f) ? 2 : 3;
        }
        if (cur == 2) {
            if (screenCell < 38.0f) return 1;
            if (screenCell > 66.0f) return 3;
            return 2;
        }
        if (screenCell < 38.0f) return 1;
        if (screenCell < 60.0f) return 2;
        return 3;
    }
    const float targetH = std::min(float(availH), float(availW) * (890.0f / 1273.0f));
    if (!useHysteresis || cur < 1 || cur > 3) {
        if (targetH <= 450.0f) return 1;
        if (targetH <= 700.0f) return 2;
        return 3;
    }
    if (cur == 1) {
        if (targetH <= 475.0f) return 1;
        return (targetH <= 725.0f) ? 2 : 3;
    }
    if (cur == 2) {
        if (targetH < 430.0f) return 1;
        if (targetH > 725.0f) return 3;
        return 2;
    }
    if (targetH < 430.0f) return 1;
    if (targetH < 675.0f) return 2;
    return 3;
}

void App::syncAutoGraphicsSet(bool useHysteresis) {
    if (effectivePreferredSet() != 0 || (!assets_.hasOriginalArt() && !assets_.isProcedural())) return;
    const int availW = frameWidth();
    const int availH = std::max(1, frameHeight() - ribbonPixels());
    const int desired = chooseAutoSet(availW, availH, useHysteresis);
    if (desired == assets_.layout().sizeSet) return;
    if (assets_.reloadGraphicsSet(renderer_, desired)) {
        boardRenderer_.rebuildSprites(assets_);
        ui_.setAssets(&assets_);
        boardUi_.setAssets(&assets_);
        updateFrameMetrics();
    }
}

void App::updateFrameMetrics() {
    const int fw = frameWidth();
    const int fh = frameHeight();
    const int ribbonPx = ribbonPixels();
    const int availW = std::max(1, fw);
    const int availH = std::max(1, fh - ribbonPx);

    ViewInputs vin;
    vin.screenW = float(availW);
    vin.screenH = float(availH);
    vin.insets = Platform::isTouchUi() ? Platform::safeInsets(window_) : Insets{};
    vin.dp = displayScale_;
    vin.touchUi = Platform::isTouchUi();
    if (assets_.hasStyledArt()) {
        auto sw = [](const Sprite& s, float fb) {
            return s.valid ? (s.logicalW > 0.0f ? s.logicalW : s.src.w) : fb;
        };
        auto sh = [](const Sprite& s, float fb) {
            return s.valid ? (s.logicalH > 0.0f ? s.logicalH : s.src.h) : fb;
        };
        const Sprite sb = assets_.sprite("soundbutton_enabled");
        const Sprite mb = assets_.sprite("musicbutton_enabled");
        vin.soundBtnW = sw(sb, 85.0f);
        vin.soundBtnH = sh(sb, 85.0f);
        vin.musicBtnW = sw(mb, 85.0f);
        vin.musicBtnH = sh(mb, 85.0f);
    } else {
        vin.soundBtnW = vin.soundBtnH = 36.0f;
        vin.musicBtnW = vin.musicBtnH = 36.0f;
    }

    view_ = computeGameView(assets_.layout(), game_.timeBased(), vin);
    const int gw = std::max(1, view_.canvasW);
    const int gh = std::max(1, view_.canvasH);

    const float fitScale = std::min(float(availW) / float(gw), float(availH) / float(gh));
    float scale = fitScale;
    if (!Platform::isTouchUi() && effectivePreferredSet() != 0) {
        const float maxScale = std::max(1.0f, displayScale_);
        scale = std::min(fitScale, maxScale);
    }
    gameCanvasScale_ = (scale > 0.0f && std::isfinite(scale)) ? scale : 1.0f;

    const float drawW = std::max(1.0f, std::round(float(gw) * gameCanvasScale_));
    const float drawH = std::max(1.0f, std::round(float(gh) * gameCanvasScale_));
    const float ox = std::floor((float(availW) - drawW) * 0.5f);
    const float oy = float(ribbonPx) + std::floor((float(availH) - drawH) * 0.5f);
    gameCanvasRect_ = SDL_FRect{ox, oy, drawW, drawH};
    dialogs_.setMetrics(currentViewMetrics());
}

void App::ensureFrame(int w, int h) {
    if (!renderer_ || w <= 0 || h <= 0) return;
    if (frame_ && frameW_ == w && frameH_ == h) return;
    if (frame_) SDL_DestroyTexture(frame_);
    frame_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32,
                               SDL_TEXTUREACCESS_TARGET, w, h);
    frameW_ = w;
    frameH_ = h;
    if (frame_) {
        SDL_SetTextureScaleMode(frame_, SDL_SCALEMODE_NEAREST);
        SDL_SetTextureBlendMode(frame_, SDL_BLENDMODE_NONE);
    }
}

void App::ensureGameFrame(int w, int h) {
    if (!renderer_ || w <= 0 || h <= 0) return;
    if (gameFrame_ && gameFrameW_ == w && gameFrameH_ == h) return;
    if (gameFrame_) SDL_DestroyTexture(gameFrame_);
    gameFrame_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32,
                                   SDL_TEXTUREACCESS_TARGET, w, h);
    gameFrameW_ = w;
    gameFrameH_ = h;
    if (gameFrame_) {
        SDL_SetTextureScaleMode(gameFrame_, SDL_SCALEMODE_NEAREST);
        SDL_SetTextureBlendMode(gameFrame_, SDL_BLENDMODE_NONE);
    }
}

bool App::toUiCoords(float wx, float wy, float& ux, float& uy) const {
    if (!renderer_) return false;
    float rx = wx;
    float ry = wy;
    SDL_RenderCoordinatesFromWindow(renderer_, wx, wy, &rx, &ry);

    int outW = 0;
    int outH = 0;
    renderOutputSize(outW, outH);
    const int fw = frameWidth();
    const int fh = frameHeight();
    const ViewTransform t = computeViewTransform(outW, outH, fw, fh);
    const float us = uiScale();
    const float fx = (rx - t.ox) / t.scale;
    const float fy = (ry - t.oy) / t.scale;
    ux = fx / us;
    uy = fy / us;
    return fx >= 0.0f && fy >= 0.0f && fx < float(fw) && fy < float(fh);
}

bool App::toBoardCanvasCoords(float wx, float wy, float& cx, float& cy) const {
    if (!renderer_) return false;
    float rx = wx;
    float ry = wy;
    SDL_RenderCoordinatesFromWindow(renderer_, wx, wy, &rx, &ry);

    int outW = 0;
    int outH = 0;
    renderOutputSize(outW, outH);
    const int fw = frameWidth();
    const int fh = frameHeight();
    const ViewTransform t = computeViewTransform(outW, outH, fw, fh);
    const float fx = (rx - t.ox) / t.scale;
    const float fy = (ry - t.oy) / t.scale;
    const int gw = std::max(1, view_.canvasW);
    const int gh = std::max(1, view_.canvasH);
    if (gameCanvasRect_.w <= 0.0f || gameCanvasRect_.h <= 0.0f) return false;
    cx = (fx - gameCanvasRect_.x) * (float(gw) / gameCanvasRect_.w);
    cy = (fy - gameCanvasRect_.y) * (float(gh) / gameCanvasRect_.h);
    return cx >= 0.0f && cy >= 0.0f && cx < float(gw) && cy < float(gh);
}

MenuCheckState App::makeMenuCheckState() const {
    MenuCheckState s;
    s.selectedModeHandle = levels_.empty() ? selectedLevel_
                                           : levels_[size_t(selectedLevel_)].handle;
    s.activeSizeSet = assets_.layout().sizeSet;
    s.preferredSet = effectivePreferredSet();
    for (const AssetPackInfo& pack : assetPacks_) {
        s.assetPackLabels.push_back(pack.label);
    }
    s.selectedAssetPack = selectedAssetPack_;
    s.autosave = settings_.autosave;
    s.showHints = settings_.showHints;
    s.fullscreen = effectiveFullscreen();
    s.pathPreview = settings_.pathPreview;
    s.colorblind = settings_.colorblind;
    s.reducedMotion = settings_.reducedMotion;
    s.proceduralGraphics = settings_.proceduralGraphics;
    s.sfxOn = !mute_ && settings_.sfxOn;
    s.musicOn = !mute_ && settings_.musicOn;
    s.sfxVolume = settings_.sfxVolume;
    s.musicVolume = settings_.musicVolume;
    s.canUndo = (screen_ == Screen::Game) && game_.canUndo();
    s.personalLetterUnlocked = settings_.personalLetterShown || game_.score() >= 600;
    return s;
}

DialogViewData App::makeDialogViewData() const {
    DialogViewData d;
    d.game = &game_;
    d.levels = &levels_;
    d.allTime = &allTime_;
    d.highscores = &highscores_;
    d.selectedLevel = levels_.empty() ? selectedLevel_
                                      : levels_[size_t(selectedLevel_)].handle;
    d.highscoreMode = highscoreMode_;
    d.highscoreThisMonth = highscoreThisMonth_;
    d.highscoreNotice = highscoreNotice_;
    d.pendingScore = pendingScore_;
    d.pendingMode = pendingMode_;
    d.pendingRank = pendingRank_;
    d.animTime = animTime_;
    if (const auto openHint = hints_.openHint()) {
        const HintContent& hc = HintManager::content(*openHint);
        d.hintTitle = hc.title;
        d.hintBody = hc.body;
        d.hintImageKey = hc.imageKey;
    }
    return d;
}

void App::renderFrame() {
    updateFrameMetrics();
    const float us = uiScale();
    const int fw = frameWidth();
    const int fh = frameHeight();
    const int lw = logicalWidth();
    const int lh = logicalHeight();

    const int gw = std::max(1, view_.canvasW);
    const int gh = std::max(1, view_.canvasH);
    const float packScale = std::max(1.0f, std::max(assets_.layout().sheetScaleX,
                                                    assets_.layout().sheetScaleY));
    const float desiredScale = std::max(gameCanvasScale_,
                                        assets_.layout().isHdPack() ? packScale : 1.0f);
    float renderScale = std::clamp(desiredScale, 1.0f, 4.0f);
    if (assets_.isProcedural() && assets_.ensureProceduralScale(renderer_, renderScale)) {
        boardRenderer_.rebuildSprites(assets_);
    }
    if (maxTexSize_ > 0) {
        const float texCap = std::min(float(maxTexSize_) / float(gw),
                                      float(maxTexSize_) / float(gh));
        if (texCap >= 1.0f) renderScale = std::min(renderScale, texCap);
    }
    const int targetW = std::max(gw, int(std::lround(float(gw) * renderScale)));
    const int targetH = std::max(gh, int(std::lround(float(gh) * renderScale)));
    ensureGameFrame(targetW, targetH);

    const float sx = float(targetW) / float(gw);
    const float sy = float(targetH) / float(gh);
    boardUi_.setTextScale(sy);

    SDL_SetRenderTarget(renderer_, gameFrame_);
    SDL_SetRenderScale(renderer_, sx, sy);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);

    BoardViewState bvs;
    bvs.selectedX = selectedX_;
    bvs.selectedY = selectedY_;
    bvs.hoverX = boardHoverX_;
    bvs.hoverY = boardHoverY_;
    bvs.hasHover = hasBoardHover_ && (screen_ == Screen::Game) && !menuBar_.isOpen();
    bvs.animTime = animTime_;
    bvs.pathPreview = settings_.pathPreview;
    bvs.colorblind = settings_.colorblind;
    bvs.reducedMotion = settings_.reducedMotion;
    bvs.musicOn = !mute_ && settings_.musicOn;
    bvs.sfxOn = !mute_ && settings_.sfxOn;
    bvs.comboDisplay = comboDisplay_;
    bvs.comboIn = comboIn_;
    bvs.comboOut = comboOut_;
    bvs.hasHintOffer = hints_.hasPendingOffer();
    bvs.hintCloudProgress = hints_.cloudPopProgress();
    bvs.hintCloudIdleTime = hints_.cloudIdleTime();
    bvs.showTouchControls = Platform::isTouchUi();
    bvs.pressedTouchBtn = pressedTouchBtn_;

    boardRenderer_.render(boardUi_, assets_, game_, bvs, view_);

    if (Platform::isAndroid()) {
        SDL_SetRenderTarget(renderer_, nullptr);
        SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
        SDL_SetRenderDrawColor(renderer_, 7, 11, 20, 255);
        SDL_RenderClear(renderer_);
    } else {
        ensureFrame(fw, fh);
        SDL_SetRenderTarget(renderer_, frame_);
        SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
        SDL_SetRenderDrawColor(renderer_, 7, 11, 20, 255);
        SDL_RenderClear(renderer_);
    }

    if (gameFrame_) {
        const bool exact1x = (view_.kind == ViewKind::Baked) &&
                             (targetW == gw && targetH == gh) &&
                             std::abs(gameCanvasScale_ - 1.0f) < 0.002f &&
                             !assets_.layout().isHdPack();
        SDL_SetTextureScaleMode(gameFrame_, exact1x ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
        SDL_RenderTexture(renderer_, gameFrame_, nullptr, &gameCanvasRect_);
    }

    ui_.setTextScale(us);
    SDL_SetRenderScale(renderer_, us, us);

    const ViewMetrics vm = currentViewMetrics();
    dialogs_.setMetrics(vm);
    if (screen_ != Screen::Game) {
        const DialogViewData dv = makeDialogViewData();
        dialogs_.draw(ui_, assets_, screen_, lw, lh, uiMouseX_, uiMouseY_, dv);
    }

    const MenuCheckState mcs = makeMenuCheckState();
    std::string rightStatus;
    if (!levels_.empty() && lw >= 500) {
        rightStatus = levels_[size_t(selectedLevel_)].name + "  ·  " +
                      std::to_string(game_.score()) + " PTS";
    }
    if (Platform::isTouchUi()) {
        if (touchMenu_.isOpen()) {
            menuBar_.prepareEntries(mcs);
            const std::string mobStatus = levels_.empty()
                                              ? std::string()
                                              : (levels_[size_t(selectedLevel_)].name + "  ·  " +
                                                 std::to_string(game_.score()) + " pts");
            touchMenu_.draw(ui_, vm, mcs, menuBar_.entries(), mobStatus);
        }
    } else {
        menuBar_.draw(ui_, lw, lh, uiMouseX_, uiMouseY_, mcs, rightStatus);
    }

    if (backToastTimer_ > 0.0f) {
        const std::string msg = "Press Back again to exit";
        const int fontSz = 13;
        const float tw = ui_.textWidth(msg, fontSz);
        const float pw = tw + 28.0f;
        const float ph = 34.0f;
        const float px = (float(lw) - pw) * 0.5f;
        const float py = float(lh) - vm.insets.bottom - ph - 20.0f;
        const Uint8 a = Uint8(std::clamp(backToastTimer_ * 2.0f, 0.0f, 1.0f) * 235.0f);
        ui_.drawModernBadge(SDL_FRect{px, py, pw, ph}, msg, fontSz,
                            SDL_Color{16, 26, 44, a},
                            SDL_Color{96, 152, 224, a},
                            SDL_Color{240, 248, 255, a});
    }

    SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
}

void App::presentFrame() {
    if (Platform::isAndroid()) return;
    SDL_SetRenderTarget(renderer_, nullptr);
    int outW = 0;
    int outH = 0;
    renderOutputSize(outW, outH);
    if (outW <= 0 || outH <= 0) return;

    const int fw = frameWidth();
    const int fh = frameHeight();
    if (fw == outW && fh == outH) {
        SDL_FRect dst{0.0f, 0.0f, float(outW), float(outH)};
        SDL_RenderTexture(renderer_, frame_, nullptr, &dst);
        return;
    }

    const ViewTransform t = computeViewTransform(outW, outH, fw, fh);
    SDL_FRect dst{t.ox, t.oy, float(fw) * t.scale, float(fh) * t.scale};

    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    SDL_RenderTexture(renderer_, frame_, nullptr, &dst);
}

void App::render() {
    renderFrame();
    presentFrame();
}

int App::run() {
    Uint64 last = SDL_GetPerformanceCounter();
    const double perfFreq = double(SDL_GetPerformanceFrequency());
    double accumulator = 0.0;

    while (running_) {
        ui_.setTextScale(uiScale());

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                running_ = false;
            } else if (e.type == SDL_EVENT_TEXT_INPUT) {
                if (screen_ == Screen::NameEntry) {
                    dialogs_.handleTextInput(screen_, e.text.text);
                }
            } else if (e.type == SDL_EVENT_KEY_DOWN) {
                const SDL_Keycode key = e.key.key;
                const SDL_Keymod mod = e.key.mod;
                const bool ctrl = (mod & SDL_KMOD_CTRL) != 0;
                const bool alt = (mod & SDL_KMOD_ALT) != 0;

                if (key == SDLK_AC_BACK) {
                    if (touchMenu_.isOpen()) {
                        touchMenu_.close();
                    } else if (menuBar_.isOpen()) {
                        menuBar_.close();
                    } else if (screen_ != Screen::Game) {
                        const DialogAction act = dialogs_.handleKey(
                            screen_, SDLK_ESCAPE, mod, makeDialogViewData());
                        handleDialogAction(act);
                    } else if (selectedX_ >= 0) {
                        selectedX_ = selectedY_ = -1;
                        dragCandidate_ = false;
                        deselectOnRelease_ = false;
                    } else if (backToastTimer_ > 0.0f) {
                        running_ = false;
                    } else {
                        backToastTimer_ = 2.0f;
                    }
                    continue;
                }

                if (screen_ == Screen::NameEntry || screen_ == Screen::Confirm) {
                    if (ctrl && key == SDLK_Q) {
                        running_ = false;
                    } else if (key == SDLK_F11) {
                        toggleFullscreen();
                    } else {
                        const DialogAction act = dialogs_.handleKey(
                            screen_, key, mod, makeDialogViewData());
                        handleDialogAction(act);
                    }
                } else if (menuBar_.isOpen()) {
                    if (ctrl && key == SDLK_Q) {
                        running_ = false;
                    } else if (key == SDLK_F11) {
                        toggleFullscreen();
                    } else {
                        int activatedId = 0;
                        menuBar_.handleKey(ui_, logicalWidth(), logicalHeight(),
                                           key, makeMenuCheckState(), activatedId);
                        if (activatedId != 0) activateMenu(activatedId);
                    }
                } else if (key == SDLK_ESCAPE) {
                    if (screen_ != Screen::Game) {
                        const DialogAction act = dialogs_.handleKey(
                            screen_, key, mod, makeDialogViewData());
                        handleDialogAction(act);
                    } else {
                        selectedX_ = selectedY_ = -1;
                        dragCandidate_ = false;
                        deselectOnRelease_ = false;
                    }
                } else if (key == SDLK_F11) {
                    toggleFullscreen();
                } else if (key == SDLK_F1) {
                    menuBar_.close();
                    dialogs_.setTutorialPage(0);
                    setScreen(Screen::Tutorial);
                } else if (ctrl && key == SDLK_N) {
                    menuBar_.close();
                    startGame(selectedLevel_);
                } else if (ctrl && key == SDLK_Z) {
                    if (screen_ == Screen::Game) {
                        menuBar_.close();
                        performUndo();
                    }
                } else if (ctrl && key == SDLK_Q) {
                    running_ = false;
                } else if (key == SDLK_M && !ctrl && !alt && screen_ == Screen::Game) {
                    toggleMusic();
                } else if (alt) {
                    const auto& entries = menuBar_.entries();
                    for (int i = 0; i < int(entries.size()); ++i) {
                        const char accel = MenuBar::mnemonicChar(entries[size_t(i)].label);
                        if (accel != '\0' && key == SDL_Keycode(accel)) {
                            menuBar_.setMenuPath({i});
                            break;
                        }
                    }
                } else if (screen_ != Screen::Game) {
                    const DialogAction act = dialogs_.handleKey(
                        screen_, key, mod, makeDialogViewData());
                    handleDialogAction(act);
                }
            } else if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
                windowFocused_ = false;
                menuBar_.close();
                touchMenu_.close();
                pressedTouchBtn_ = -1;
                dragCandidate_ = false;
                dragSourceX_ = dragSourceY_ = -1;
                deselectOnRelease_ = false;
            } else if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
                windowFocused_ = true;
            } else if (e.type == SDL_EVENT_WINDOW_MINIMIZED ||
                       e.type == SDL_EVENT_WINDOW_HIDDEN) {
                windowMinimized_ = true;
                menuBar_.close();
                touchMenu_.close();
                pressedTouchBtn_ = -1;
                dragCandidate_ = false;
                dragSourceX_ = dragSourceY_ = -1;
                deselectOnRelease_ = false;
            } else if (e.type == SDL_EVENT_WINDOW_RESTORED ||
                       e.type == SDL_EVENT_WINDOW_EXPOSED) {
                windowMinimized_ = false;
            } else if (e.type == SDL_EVENT_RENDER_DEVICE_RESET) {
                reloadGpuResources();
            } else if (e.type == SDL_EVENT_RENDER_TARGETS_RESET) {
                // frame_ and gameFrame_ are re-rendered every frame.
            } else if (e.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED ||
                       e.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
                       e.type == SDL_EVENT_DISPLAY_CONTENT_SCALE_CHANGED ||
                       e.type == SDL_EVENT_DISPLAY_USABLE_BOUNDS_CHANGED ||
                       e.type == SDL_EVENT_WINDOW_SAFE_AREA_CHANGED ||
                       e.type == SDL_EVENT_WINDOW_SHOWN ||
                       e.type == SDL_EVENT_WINDOW_RESIZED ||
                       e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                if (e.type == SDL_EVENT_WINDOW_SHOWN) {
                    windowMinimized_ = false;
                }
                refreshDisplayMetrics();
                updateFrameMetrics();
                syncAutoGraphicsSet(true);
            } else if (e.type == SDL_EVENT_MOUSE_MOTION) {
                const bool isTouch = (e.motion.which == SDL_TOUCH_MOUSEID) || Platform::isTouchUi();
                float ux = 0.0f;
                float uy = 0.0f;
                toUiCoords(e.motion.x, e.motion.y, ux, uy);
                if (isTouch) {
                    uiMouseX_ = -1000.0f;
                    uiMouseY_ = -1000.0f;
                    if (touchMenu_.isOpen()) {
                        const MenuCheckState mcs = makeMenuCheckState();
                        menuBar_.prepareEntries(mcs);
                        touchMenu_.handleMotion(currentViewMetrics(), ux, uy, mcs, menuBar_.entries());
                        continue;
                    }
                    if (screen_ != Screen::Game) {
                        dialogs_.setMetrics(currentViewMetrics());
                        dialogs_.handleTouchMotion(screen_, logicalWidth(), logicalHeight(), ux, uy);
                        continue;
                    }
                    if (dragCandidate_ && !dragSlopPassed_) {
                        const float dx = e.motion.x - dragStartWinX_;
                        const float dy = e.motion.y - dragStartWinY_;
                        const float slop = 8.0f * std::max(1.0f, displayScale_ / std::max(0.5f, pixelDensity_));
                        if (dx * dx + dy * dy >= slop * slop) {
                            dragSlopPassed_ = true;
                        }
                    }
                    if (screen_ == Screen::Game && dragCandidate_ && dragSlopPassed_) {
                        float cx = 0.0f;
                        float cy = 0.0f;
                        if (toBoardCanvasCoords(e.motion.x, e.motion.y, cx, cy)) {
                            int hx = -1;
                            int hy = -1;
                            hasBoardHover_ = boardRenderer_.cellAt(view_, cx, cy, hx, hy);
                            boardHoverX_ = hx;
                            boardHoverY_ = hy;
                        } else {
                            hasBoardHover_ = false;
                            boardHoverX_ = boardHoverY_ = -1;
                        }
                    } else {
                        hasBoardHover_ = false;
                        boardHoverX_ = boardHoverY_ = -1;
                    }
                } else {
                    uiMouseX_ = ux;
                    uiMouseY_ = uy;
                    if (screen_ != Screen::NameEntry && screen_ != Screen::Confirm) {
                        menuBar_.handleMotion(ui_, logicalWidth(), logicalHeight(),
                                              ux, uy, makeMenuCheckState());
                    }

                    float cx = 0.0f;
                    float cy = 0.0f;
                    if (screen_ == Screen::Game && !menuBar_.isOpen() &&
                        toBoardCanvasCoords(e.motion.x, e.motion.y, cx, cy)) {
                        int hx = -1;
                        int hy = -1;
                        hasBoardHover_ = boardRenderer_.cellAt(view_, cx, cy, hx, hy);
                        boardHoverX_ = hx;
                        boardHoverY_ = hy;
                    } else {
                        hasBoardHover_ = false;
                        boardHoverX_ = boardHoverY_ = -1;
                    }
                }
            } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                if (e.button.button == SDL_BUTTON_LEFT) {
                    const bool isTouch = (e.button.which == SDL_TOUCH_MOUSEID) || Platform::isTouchUi();
                    float ux = 0.0f;
                    float uy = 0.0f;
                    toUiCoords(e.button.x, e.button.y, ux, uy);
                    uiMouseX_ = isTouch ? -1000.0f : ux;
                    uiMouseY_ = isTouch ? -1000.0f : uy;

                    if (Platform::isTouchUi() && touchMenu_.isOpen()) {
                        const MenuCheckState mcs = makeMenuCheckState();
                        menuBar_.prepareEntries(mcs);
                        touchMenu_.handleDown(currentViewMetrics(), ux, uy, mcs, menuBar_.entries());
                        continue;
                    }

                    if (!Platform::isTouchUi() &&
                        screen_ != Screen::NameEntry && screen_ != Screen::Confirm) {
                        int activatedId = 0;
                        if (menuBar_.handleClick(ui_, logicalWidth(), logicalHeight(),
                                                 ux, uy, makeMenuCheckState(), activatedId)) {
                            if (activatedId != 0) activateMenu(activatedId);
                            continue;
                        }
                    }

                    if (screen_ != Screen::Game) {
                        dialogs_.setMetrics(currentViewMetrics());
                        if (Platform::isTouchUi()) {
                            if (screen_ == Screen::NameEntry && window_ &&
                                pointInRect(ux, uy, dialogs_.nameInputRect(logicalWidth(), logicalHeight()))) {
                                SDL_StartTextInput(window_);
                            }
                            dialogs_.handleTouchDown(screen_, logicalWidth(), logicalHeight(), ux, uy);
                        } else {
                            const DialogAction act = dialogs_.handleClick(
                                screen_, logicalWidth(), logicalHeight(),
                                ux, uy, makeDialogViewData());
                            handleDialogAction(act);
                        }
                        continue;
                    }

                    float cx = 0.0f;
                    float cy = 0.0f;
                    if (!toBoardCanvasCoords(e.button.x, e.button.y, cx, cy)) {
                        selectedX_ = selectedY_ = -1;
                        deselectOnRelease_ = false;
                        continue;
                    }

                    if (Platform::isTouchUi()) {
                        pressedTouchBtn_ = -1;
                        if (pointInRect(cx, cy, view_.undoBtn)) { pressedTouchBtn_ = 0; continue; }
                        if (pointInRect(cx, cy, view_.newBtn)) { pressedTouchBtn_ = 1; continue; }
                        if (pointInRect(cx, cy, view_.menuBtn)) { pressedTouchBtn_ = 2; continue; }
                        if (pointInRect(cx, cy, boardRenderer_.soundButtonRect(view_))) { pressedTouchBtn_ = 3; continue; }
                        if (pointInRect(cx, cy, boardRenderer_.musicButtonRect(view_))) { pressedTouchBtn_ = 4; continue; }
                    } else {
                        if (pointInRect(cx, cy, boardRenderer_.soundButtonRect(view_))) {
                            toggleSfx();
                            continue;
                        }
                        if (pointInRect(cx, cy, boardRenderer_.musicButtonRect(view_))) {
                            toggleMusic();
                            continue;
                        }
                    }
                    if (hints_.hasPendingOffer()) {
                        const SDL_FRect cloudRect = boardRenderer_.hintCloudRect(
                            assets_, view_, hints_.cloudPopProgress(), hints_.cloudIdleTime(),
                            settings_.reducedMotion);
                        if (pointInRect(cx, cy, cloudRect)) {
                            if (hints_.openOfferedHint()) {
                                saveCurrentSettings();
                                dialogs_.setHintDontShowAgain(false);
                                setScreen(Screen::Hint);
                            }
                            continue;
                        }
                    }

                    int bx = -1;
                    int by = -1;
                    if (!game_.gameOver() && !game_.isBusy() && !game_.moveAnim().active &&
                        boardRenderer_.cellAt(view_, cx, cy, bx, by) &&
                        selectedX_ >= 0 && bx == selectedX_ && by == selectedY_) {
                        dragCandidate_ = true;
                        dragSlopPassed_ = false;
                        dragStartWinX_ = e.button.x;
                        dragStartWinY_ = e.button.y;
                        dragSourceX_ = selectedX_;
                        dragSourceY_ = selectedY_;
                        deselectOnRelease_ = true;
                    } else {
                        deselectOnRelease_ = false;
                        handleBoardClick(cx, cy);
                        if (screen_ == Screen::Game && selectedX_ >= 0 &&
                            !game_.gameOver() && !game_.isBusy() && !game_.moveAnim().active &&
                            boardRenderer_.cellAt(view_, cx, cy, bx, by) &&
                            bx == selectedX_ && by == selectedY_) {
                            dragCandidate_ = true;
                            dragSlopPassed_ = false;
                            dragStartWinX_ = e.button.x;
                            dragStartWinY_ = e.button.y;
                            dragSourceX_ = selectedX_;
                            dragSourceY_ = selectedY_;
                        }
                    }
                } else if (e.button.button == SDL_BUTTON_RIGHT) {
                    if (menuBar_.isOpen()) {
                        menuBar_.close();
                    } else {
                        selectedX_ = selectedY_ = -1;
                        dragCandidate_ = false;
                        deselectOnRelease_ = false;
                    }
                }
            } else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP) {
                if (e.button.button == SDL_BUTTON_LEFT) {
                    const bool isTouch = (e.button.which == SDL_TOUCH_MOUSEID) || Platform::isTouchUi();
                    if (isTouch) {
                        hasBoardHover_ = false;
                        boardHoverX_ = boardHoverY_ = -1;
                    }

                    if (Platform::isTouchUi() && touchMenu_.isOpen()) {
                        float ux = 0.0f;
                        float uy = 0.0f;
                        toUiCoords(e.button.x, e.button.y, ux, uy);
                        const MenuCheckState mcs = makeMenuCheckState();
                        menuBar_.prepareEntries(mcs);
                        int activatedId = 0;
                        touchMenu_.handleUp(currentViewMetrics(), ux, uy, mcs,
                                            menuBar_.entries(), activatedId);
                        if (activatedId != 0) activateMenu(activatedId);
                        pressedTouchBtn_ = -1;
                        dragCandidate_ = false;
                        dragSlopPassed_ = false;
                        deselectOnRelease_ = false;
                        continue;
                    }

                    if (Platform::isTouchUi() && screen_ != Screen::Game) {
                        float ux = 0.0f;
                        float uy = 0.0f;
                        toUiCoords(e.button.x, e.button.y, ux, uy);
                        dialogs_.setMetrics(currentViewMetrics());
                        DialogAction act;
                        if (dialogs_.handleTouchUp(screen_, logicalWidth(), logicalHeight(),
                                                   ux, uy, makeDialogViewData(), act)) {
                            handleDialogAction(act);
                        }
                        dragCandidate_ = false;
                        dragSlopPassed_ = false;
                        deselectOnRelease_ = false;
                        continue;
                    }

                    if (Platform::isTouchUi() && pressedTouchBtn_ >= 0) {
                        const int btn = pressedTouchBtn_;
                        pressedTouchBtn_ = -1;
                        float cx = 0.0f;
                        float cy = 0.0f;
                        if (screen_ == Screen::Game && toBoardCanvasCoords(e.button.x, e.button.y, cx, cy)) {
                            if (btn == 0 && pointInRect(cx, cy, view_.undoBtn)) performUndo();
                            else if (btn == 1 && pointInRect(cx, cy, view_.newBtn)) startGame(selectedLevel_);
                            else if (btn == 2 && pointInRect(cx, cy, view_.menuBtn)) touchMenu_.open();
                            else if (btn == 3 && pointInRect(cx, cy, boardRenderer_.soundButtonRect(view_))) toggleSfx();
                            else if (btn == 4 && pointInRect(cx, cy, boardRenderer_.musicButtonRect(view_))) toggleMusic();
                        }
                        dragCandidate_ = false;
                        dragSlopPassed_ = false;
                        deselectOnRelease_ = false;
                        continue;
                    }

                    if (!menuBar_.isOpen() && !touchMenu_.isOpen() && dragCandidate_ &&
                        screen_ == Screen::Game &&
                        !game_.gameOver() && !game_.isBusy() && !game_.moveAnim().active) {
                        float cx = 0.0f;
                        float cy = 0.0f;
                        int bx = -1;
                        int by = -1;
                        if ((!isTouch || dragSlopPassed_) &&
                            toBoardCanvasCoords(e.button.x, e.button.y, cx, cy) &&
                            boardRenderer_.cellAt(view_, cx, cy, bx, by)) {
                            if (bx == dragSourceX_ && by == dragSourceY_) {
                                if (deselectOnRelease_) {
                                    selectedX_ = selectedY_ = -1;
                                }
                            } else if (game_.canMove(dragSourceX_, dragSourceY_, bx, by)) {
                                if (game_.move(dragSourceX_, dragSourceY_, bx, by)) {
                                    selectedX_ = selectedY_ = -1;
                                    hints_.recordDragMove();
                                    handleGameEvents();
                                }
                            } else if (game_.at(bx, by).empty()) {
                                audio_.play("error", 0.4f);
                                hints_.offer(HintId::InvalidMove);
                            }
                        } else if (isTouch && !dragSlopPassed_ && deselectOnRelease_) {
                            selectedX_ = selectedY_ = -1;
                        }
                    }
                    dragCandidate_ = false;
                    dragSlopPassed_ = false;
                    dragSourceX_ = dragSourceY_ = -1;
                    deselectOnRelease_ = false;
                }
            }
        }

        const Uint64 now = SDL_GetPerformanceCounter();
        double frame = double(now - last) / perfFreq;
        last = now;
        frame = std::min(frame, 0.25);
        accumulator += frame;
        int steps = 0;
        while (accumulator >= FIXED_STEP && steps < 8) {
            update(float(FIXED_STEP));
            accumulator -= FIXED_STEP;
            ++steps;
        }
        if (steps == 8) accumulator = 0.0;

        render();
        SDL_RenderPresent(renderer_);
    }
    return 0;
}

void App::randomMoves(Game& game, int count, uint32_t seed) {
    std::mt19937 rng(seed);
    for (int i = 0; i < count; ++i) {
        if (game.gameOver()) break;
        std::vector<std::pair<Cell, Cell>> legal;
        for (int fy = 0; fy < Game::N; ++fy) {
            for (int fx = 0; fx < Game::N; ++fx) {
                if (!game.at(fx, fy).movable()) continue;
                const std::vector<Cell> cells = game.reachableCells(fx, fy);
                for (const Cell& c : cells) legal.push_back({{fx, fy}, c});
            }
        }
        if (legal.empty()) break;
        const auto& m = legal[rng() % legal.size()];
        game.move(m.first.x, m.first.y, m.second.x, m.second.y);
        game.takeEvents();
        game.updateAnimations(game.moveAnim().duration + 0.01f);
        for (int s = 0; s < 80 && game.isBusy(); ++s) {
            game.updateAnimations(0.1f);
        }
        game.takeEvents();
        game.tick(0.016f);
    }
    for (int s = 0; s < 80 && game.isBusy(); ++s) {
        game.updateAnimations(0.1f);
    }
    game.updateAnimations(1.0f);
}

bool App::setupPathDemo() {
    if (levels_.empty()) return false;
    std::vector<Cell> best;
    Cell bestSource{-1, -1};
    for (int fy = 0; fy < Game::N; ++fy) {
        for (int fx = 0; fx < Game::N; ++fx) {
            if (!game_.at(fx, fy).movable()) continue;
            const std::vector<Cell> destinations = game_.reachableCells(fx, fy);
            for (const Cell& dst : destinations) {
                const std::vector<Cell> path = game_.findPath(fx, fy, dst.x, dst.y);
                if (path.size() > best.size()) {
                    best = path;
                    bestSource = {fx, fy};
                }
            }
        }
    }
    if (best.size() < 2 || bestSource.x < 0) return false;
    selectedX_ = bestSource.x;
    selectedY_ = bestSource.y;
    const Cell dst = best.back();
    boardHoverX_ = dst.x;
    boardHoverY_ = dst.y;
    hasBoardHover_ = true;

    updateFrameMetrics();
    const int gw = std::max(1, view_.canvasW);
    const int gh = std::max(1, view_.canvasH);
    const SDL_FPoint center = view_.cellCenter(dst.x, dst.y);
    const float cx = center.x;
    const float cy = center.y;
    const float us = uiScale();
    const float fx = gameCanvasRect_.x + cx * (gameCanvasRect_.w / float(gw));
    const float fy = gameCanvasRect_.y + cy * (gameCanvasRect_.h / float(gh));
    uiMouseX_ = fx / us;
    uiMouseY_ = fy / us;
    return true;
}

int App::rulesTest() {
    persistOnExit_ = false;
    int failures = 0;
    auto check = [&](bool cond, const char* what) {
        if (!cond) {
            std::printf("rules FAIL: %s\n", what);
            ++failures;
        }
    };
    auto reg = [](int c) { Piece p; p.kind = PieceKind::Regular; p.color = c; return p; };
    auto two = [](int a, int b) {
        Piece p; p.kind = PieceKind::TwoColor; p.color = a; p.color2 = b; return p;
    };
    auto kind = [](PieceKind k) { Piece p; p.kind = k; return p; };
    auto base = [] {
        LevelData l;
        l.startBalls = 0;
        l.minimumRowSize = 5;
        l.regularColors = 9;
        l.timeBased = false;
        l.startTimeLeft = 100;
        return l;
    };

    // Upgraded xoshiro256** PRNG + unbiased bounded draws (replacing 32-bit LCG).
    {
        GameRng rA;
        GameRng rB;
        rA.seed(0);
        rB.seed(1);
        check((rA.s[0] | rA.s[1] | rA.s[2] | rA.s[3]) != 0,
              "xoshiro256** never initializes to all-zero state");
        GameRng rCopy;
        rCopy.seed(1);
        bool seqSame = true;
        for (int i = 0; i < 200; ++i) {
            if (rB.next() != rCopy.next()) seqSame = false;
        }
        bool boundsSame = true;
        bool inRange = true;
        for (int i = 0; i < 200; ++i) {
            const uint64_t ba = rB.bounded(2253);
            const uint64_t bb = rCopy.bounded(2253);
            if (ba != bb) boundsSame = false;
            if (bb >= 2253) inRange = false;
        }
        check(seqSame && boundsSame, "xoshiro256** sequence is deterministic for a fixed seed");
        check(inRange, "GameRng::bounded stays strictly in [0, bound)");
        check(rA.next() != rB.next(), "distinct seeds diverge immediately");
    }

    // A fixed seed must reproduce the whole start position, including the
    // preview queue, because every draw goes through the same generator.
    {
        LevelData l = base();
        l.startBalls = 9;
        l.startNewBallsPerMove = 3;
        Game a;
        a.setSeed(1234);
        a.start(l);
        Game b;
        b.setSeed(1234);
        b.start(l);
        bool same = true;
        for (int y = 0; y < Game::N; ++y) {
            for (int x = 0; x < Game::N; ++x) {
                const Piece& pa = a.at(x, y);
                const Piece& pb = b.at(x, y);
                if (pa.kind != pb.kind || pa.color != pb.color ||
                    pa.color2 != pb.color2) {
                    same = false;
                }
            }
        }
        if (a.preview().size() != b.preview().size()) {
            same = false;
        } else {
            for (size_t i = 0; i < a.preview().size(); ++i) {
                const Piece& pa = a.preview()[i];
                const Piece& pb = b.preview()[i];
                if (pa.kind != pb.kind || pa.color != pb.color ||
                    pa.color2 != pb.color2 || pa.mult != pb.mult) {
                    same = false;
                }
            }
        }
        check(same, "same seed reproduces the start board and preview");
    }

    // Saving and loading must restore the exact generator state, not just the
    // seed, so a resumed game continues the original sequence.
    {
        LevelData l = base();
        l.startBalls = 9;
        l.startNewBallsPerMove = 3;
        Game saved;
        saved.setSeed(777);
        saved.start(l);
        std::stringstream state;
        check(saved.saveState(state), "save writes a game state");

        Game restored;
        restored.setSeed(1);
        std::istringstream in(state.str());
        check(restored.loadState(in), "load restores a game state");

        saved.start(l);
        restored.start(l);
        bool same = true;
        for (int y = 0; y < Game::N; ++y) {
            for (int x = 0; x < Game::N; ++x) {
                const Piece& pa = saved.at(x, y);
                const Piece& pb = restored.at(x, y);
                if (pa.kind != pb.kind || pa.color != pb.color ||
                    pa.color2 != pb.color2) {
                    same = false;
                }
            }
        }
        check(same, "save/load preserves the RNG sequence");
    }

    // 5 in a row: 3 points.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugResolve();
        check(g.score() == 3, "5-row = 3");
        check(g.totalRows() == 1, "statistics count the row");
        check(g.totalBalls() == 5, "statistics count dissolved balls");
        check(g.longestRow() == 5, "statistics track the longest row");
        check(g.bestCombo() == 1, "statistics track the combo");
        check(g.highestMoveScore() == 3, "statistics track the best move");
    }
    // 6 in a row: 5 points.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 6; ++x) g.debugSet(x, 0, reg(2));
        g.debugResolve();
        check(g.score() == 5, "6-row = 5");
    }
    // 5 on a diagonal: treated as length 6 -> 5 points.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int i = 0; i < 5; ++i) g.debugSet(i, i, reg(2));
        g.debugResolve();
        check(g.score() == 5, "5-diagonal = 5");
    }
    // 3x multiplier multiplies the row: 3 * 3 = 9.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 4; ++x) g.debugSet(x, 0, reg(2));
        Piece m = kind(PieceKind::Multiplier); m.mult = 3;
        g.debugSet(4, 0, m);
        g.debugResolve();
        check(g.score() == 9, "3x row = 9");
    }
    // Joker is a wildcard: 4 red + joker = 5-row.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 4; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(4, 0, kind(PieceKind::Joker));
        g.debugResolve();
        check(g.score() == 3, "4 red + joker = 3");
    }
    // All jokers is not a valid row.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 5; ++x) g.debugSet(x, 0, kind(PieceKind::Joker));
        g.debugResolve();
        check(g.score() == 0, "all jokers = 0");
    }
    // A joker directly below an incompatible ball still completes the coloured
    // run on its other side.
    {
        Game g; g.start(base()); g.debugClearBoard();
        g.debugSet(7, 2, reg(0));
        g.debugSet(7, 3, kind(PieceKind::Joker));
        for (int y = 4; y <= 7; ++y) g.debugSet(7, y, reg(4));
        g.debugResolve();
        check(g.score() == 3, "joker anchors the run below a blocker");
        check(g.at(7, 3).empty(), "joker above a yellow run is consumed");
        check(g.at(7, 7).empty(), "yellow run is consumed");
        check(g.at(7, 2).kind == PieceKind::Regular, "blocker above survives");
    }
    // The mirrored case: the joker is at the bottom, the blocker below it.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int y = 1; y <= 4; ++y) g.debugSet(2, y, reg(4));
        g.debugSet(2, 5, kind(PieceKind::Joker));
        g.debugSet(2, 6, reg(0));
        g.debugResolve();
        check(g.score() == 3, "joker below a yellow run clears");
    }
    // A joker cannot bridge two unrelated colours.
    {
        Game g; g.start(base()); g.debugClearBoard();
        g.debugSet(0, 0, reg(0));
        g.debugSet(1, 0, reg(0));
        g.debugSet(2, 0, kind(PieceKind::Joker));
        g.debugSet(3, 0, reg(1));
        g.debugSet(4, 0, reg(1));
        g.debugResolve();
        check(g.score() == 0, "joker does not bridge two colours");
    }
    // Two-colour red/orange fits a red row.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 3; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(3, 0, two(2, 6));
        g.debugSet(4, 0, two(2, 6));
        g.debugResolve();
        check(g.score() == 3, "red + red/orange = 3");
    }
    // Two-colour blue/white does not fit a red row.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 3; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(3, 0, two(1, 3));
        g.debugSet(4, 0, two(1, 3));
        g.debugResolve();
        check(g.score() == 0, "red + blue/white = 0");
    }
    // Two rows in one move: combo 2, score (3+3)*2 = 12.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 5; ++x) { g.debugSet(x, 0, reg(2)); g.debugSet(x, 1, reg(2)); }
        g.debugResolve();
        check(g.score() == 12, "two rows = 12");
    }
    // Dynamite removes all reds on the board, blue survives, score is row-only.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(0, 0, kind(PieceKind::Dynamite));
        g.debugSet(6, 6, reg(1)); g.debugSet(7, 6, reg(1)); g.debugSet(8, 6, reg(1));
        g.debugSet(8, 8, reg(2));
        g.debugResolve();
        check(g.score() == 3, "dynamite row = 3");
        check(g.at(8, 8).empty(), "dynamite removes reds");
        check(!g.at(6, 6).empty(), "dynamite keeps blues");
    }
    // Hourglass adds 15 seconds.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(0, 0, kind(PieceKind::Hourglass));
        g.debugResolve();
        check(g.timeLeft() == 115, "hourglass = +15s");
    }
    // Fan blows the first orthogonal ball outward to the farthest empty cell.
    {
        LevelData l = base();
        l.startNewBallsPerMove = 0;
        Game g; g.start(l); g.debugClearBoard();
        g.debugSet(0, 0, kind(PieceKind::Propeller));
        g.debugSet(0, 2, reg(1));
        g.debugSet(7, 8, reg(3));
        check(g.move(7, 8, 8, 8), "fan trigger move accepted");
        g.updateAnimations(2.0f);
        check(g.at(0, 8).kind == PieceKind::Regular && g.at(0, 8).color == 1,
              "fan blows ball to far end");
        check(g.at(0, 2).empty(), "fan vacates origin");
    }
    // Fan direction order: orthogonal N, S, W, E. W is checked before E.
    {
        LevelData l = base();
        l.startNewBallsPerMove = 0;
        Game g; g.start(l); g.debugClearBoard();
        g.debugSet(4, 4, kind(PieceKind::Propeller));
        g.debugSet(5, 4, reg(1)); // east
        g.debugSet(3, 4, reg(1)); // west
        g.debugSet(0, 8, reg(3));
        check(g.move(0, 8, 1, 8), "fan axis move accepted");
        g.updateAnimations(g.moveAnim().duration + 0.01f);
        check(g.at(0, 4).kind == PieceKind::Regular && g.at(0, 4).color == 1,
              "fan checks west before east");
        check(g.at(3, 4).empty(), "fan vacates the west ball's origin");
        check(g.at(5, 4).kind == PieceKind::Regular && g.at(5, 4).color == 1,
              "east ball waits for next fan step");
        for (int s = 0; s < 40 && g.isBusy(); ++s) g.updateAnimations(0.1f);
        check(g.at(8, 4).kind == PieceKind::Regular && g.at(8, 4).color == 1,
              "fan then blows east ball");
    }
    // Dissolved fan uses DissolveNoop; surviving fan ignores diagonals.
    {
        LevelData l = base();
        l.startNewBallsPerMove = 0;
        Game g; g.start(l); g.debugClearBoard();
        for (int x = 0; x < 4; ++x) g.debugSet(x, 4, reg(2));
        g.debugSet(4, 4, kind(PieceKind::Propeller));
        g.debugSet(5, 4, reg(2));
        g.debugResolve();
        check(g.at(4, 4).empty(), "dissolved fan is consumed");
        check(g.propellerPushes().empty(), "dissolved fan emits no push");

        g.debugClearBoard();
        g.debugSet(0, 0, kind(PieceKind::Propeller));
        g.debugSet(2, 2, reg(1)); // diagonal only
        g.debugSet(7, 8, reg(3));
        check(g.move(7, 8, 8, 8), "diagonal fan test move accepted");
        g.updateAnimations(2.0f);
        check(g.at(2, 2).kind == PieceKind::Regular && g.at(2, 2).color == 1,
              "fan ignores diagonal balls");
    }
    // A ball with no empty cell beyond it cannot be blown.
    {
        LevelData l = base();
        l.startNewBallsPerMove = 0;
        Game g; g.start(l); g.debugClearBoard();
        g.debugSet(4, 4, kind(PieceKind::Propeller));
        g.debugSet(5, 4, reg(1));
        g.debugSet(6, 4, reg(3));
        g.debugSet(7, 4, reg(3));
        g.debugSet(8, 4, reg(3));
        g.debugSet(0, 0, reg(3));
        check(g.move(0, 0, 0, 1), "blocked fan move accepted");
        g.updateAnimations(2.0f);
        check(g.at(5, 4).kind == PieceKind::Regular && g.at(5, 4).color == 1,
              "fan does not blow a ball with no room");
        check(g.propellerPushes().empty(), "no-room fan emits no push");
    }
    // Bucket repaints the 5x5 area and leaves far pieces alone.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 4; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(4, 0, kind(PieceKind::PaintBucket));
        g.debugSet(5, 2, reg(1));
        g.debugSet(8, 8, reg(5));
        g.debugResolve();
        check(g.at(4, 0).empty(), "bucket is consumed");
        check(g.at(5, 2).kind == PieceKind::Regular, "bucket repaints near ball");
        check(g.at(8, 8).kind == PieceKind::Regular && g.at(8, 8).color == 5,
              "bucket leaves far ball alone");
    }
    // Paint bucket repaints exactly the Chebyshev-2 square and excludes the
    // last regular colour.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 4; ++x) g.debugSet(x, 4, reg(2));
        g.debugSet(4, 4, kind(PieceKind::PaintBucket));
        g.debugSet(6, 6, reg(8));
        g.debugSet(7, 7, reg(8));
        Piece tw = two(1, 3);
        g.debugSet(6, 5, tw);
        g.debugResolve();
        check(g.at(6, 6).kind == PieceKind::Regular && g.at(6, 6).color != 8,
              "bucket repaints at Chebyshev distance 2");
        check(g.at(7, 7).kind == PieceKind::Regular && g.at(7, 7).color == 8,
              "bucket leaves Chebyshev distance 3 alone");
        check(g.at(6, 5).kind == PieceKind::TwoColor && g.at(6, 5).color2 == 3,
              "bucket keeps a two-colour ball's second colour");
        check(g.at(6, 5).color >= 0 && g.at(6, 5).color <= 7,
              "bucket colour excludes the last regular colour");
    }
    // Repainted TwoColor (Green/Yellow -> non-Green/Yellow, e.g. Blue/Yellow):
    // 1. No longer clears in a 5-ball Green column, still clears in newColor or Yellow.
    // 2. pieceSprite() matches CreateSimpleColoredBallBlitter (0x004c4180) and
    //    BoardRenderer composites non-canonical distinct pairs into 4 quadrants.
    {
        bool testedRepaint = false;
        for (uint32_t s = 1; s < 64 && !testedRepaint; ++s) {
            Game g;
            g.setSeed(s);
            g.start(base());
            g.debugClearBoard();
            for (int x = 0; x < 4; ++x) g.debugSet(x, 4, reg(2));
            g.debugSet(4, 4, kind(PieceKind::PaintBucket));
            g.debugSet(6, 5, two(5, 4)); // Green/Yellow
            g.debugResolve();
            const Piece rep = g.at(6, 5);
            if (rep.kind == PieceKind::TwoColor && rep.color != 5 && rep.color != 4) {
                testedRepaint = true;
                check(rep.color2 == 4, "repainted Green/Yellow preserves color2 == 4");

                // 5-ball Green column with repainted ball must NOT clear.
                Game gGreen; gGreen.start(base()); gGreen.debugClearBoard();
                gGreen.debugSet(6, 3, reg(5));
                gGreen.debugSet(6, 4, reg(5));
                gGreen.debugSet(6, 5, rep);
                gGreen.debugSet(6, 6, reg(5));
                gGreen.debugSet(6, 7, reg(5));
                gGreen.debugResolve();
                check(gGreen.score() == 0 && gGreen.at(6, 5).kind == PieceKind::TwoColor,
                      "repainted Green/Yellow does not match Green");

                // 5-ball newColor column MUST clear.
                Game gNew; gNew.start(base()); gNew.debugClearBoard();
                gNew.debugSet(6, 3, reg(rep.color));
                gNew.debugSet(6, 4, reg(rep.color));
                gNew.debugSet(6, 5, rep);
                gNew.debugSet(6, 6, reg(rep.color));
                gNew.debugSet(6, 7, reg(rep.color));
                gNew.debugResolve();
                check(gNew.score() > 0 && gNew.at(6, 5).empty(),
                      "repainted TwoColor matches its new primary color");

                // 5-ball Yellow (color2) column MUST clear.
                Game gYel; gYel.start(base()); gYel.debugClearBoard();
                gYel.debugSet(6, 3, reg(4));
                gYel.debugSet(6, 4, reg(4));
                gYel.debugSet(6, 5, rep);
                gYel.debugSet(6, 6, reg(4));
                gYel.debugSet(6, 7, reg(4));
                gYel.debugResolve();
                check(gYel.score() > 0 && gYel.at(6, 5).empty(),
                      "repainted TwoColor still matches its preserved color2");
            }
        }
        check(testedRepaint, "found deterministic seed producing non-Green/Yellow bucket repaint");

        if (assets_.hasOriginalArt()) {
            const auto& sp = boardRenderer_.sprites();
            const Sprite* sBW = boardRenderer_.pieceSprite(two(1, 3), 0.0f, true);
            const Sprite* sRO = boardRenderer_.pieceSprite(two(2, 6), 0.0f, true);
            const Sprite* sGY = boardRenderer_.pieceSprite(two(5, 4), 0.0f, true);
            const Sprite* sBY = boardRenderer_.pieceSprite(two(1, 4), 0.0f, true);
            const Sprite* sYY = boardRenderer_.pieceSprite(two(4, 4), 0.0f, true);
            check(sBW == &sp.twoColor[0] && sRO == &sp.twoColor[1] && sGY == &sp.twoColor[2],
                  "canonical TwoColor pairs select twocolor* sprites");
            check(sBY == &sp.regular[1] && sYY == &sp.regular[4],
                  "non-canonical TwoColor pairs fall back to regular[color] in pieceSprite");

            if (renderer_) {
                Game gVis;
                gVis.start(base());
                gVis.debugClearBoard();
                gVis.debugSet(0, 0, two(1, 4)); // Blue/Yellow
                ViewInputs vin;
                vin.screenW = float(std::max(1, assets_.layout().backgroundW));
                vin.screenH = float(std::max(1, assets_.layout().backgroundH));
                vin.dp = 1.0f;
                const GameView gv = computeGameView(assets_.layout(), false, vin);
                SDL_Texture* tmp = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32,
                                                     SDL_TEXTUREACCESS_TARGET,
                                                     std::max(1, gv.canvasW), std::max(1, gv.canvasH));
                if (tmp) {
                    SDL_SetRenderTarget(renderer_, tmp);
                    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
                    SDL_RenderClear(renderer_);
                    BoardViewState bs;
                    bs.reducedMotion = true;
                    boardRenderer_.render(boardUi_, assets_, gVis, bs, gv);
                    SDL_Surface* surf = SDL_RenderReadPixels(renderer_, nullptr);
                    SDL_SetRenderTarget(renderer_, nullptr);
                    check(surf != nullptr, "ReadPixels succeeded for repainted TwoColor visual check");
                    const SDL_FPoint o = gv.cellOrigin(0, 0);
                    auto sample = [&](SDL_Surface* s, float fx, float fy, Uint8& r, Uint8& gr, Uint8& b) {
                        const int px = std::clamp(int(std::lround(o.x + gv.cell * fx)), 0, s->w - 1);
                        const int py = std::clamp(int(std::lround(o.y + gv.cell * fy)), 0, s->h - 1);
                        Uint8 a = 0;
                        SDL_ReadSurfacePixel(s, px, py, &r, &gr, &b, &a);
                    };
                    if (surf) {
                        Uint8 rTL = 0, gTL = 0, bTL = 0;
                        Uint8 rTR = 0, gTR = 0, bTR = 0;
                        Uint8 rBL = 0, gBL = 0, bBL = 0;
                        Uint8 rBR = 0, gBR = 0, bBR = 0;
                        sample(surf, 0.32f, 0.32f, rTL, gTL, bTL);
                        sample(surf, 0.68f, 0.32f, rTR, gTR, bTR);
                        sample(surf, 0.32f, 0.68f, rBL, gBL, bBL);
                        sample(surf, 0.68f, 0.68f, rBR, gBR, bBR);
                        // TL & BR should be Blue (b > r + 40); TR & BL should be Yellow (r > 120, g > 120, b < 90).
                        check(int(bTL) > int(rTL) + 40 && int(bBR) > int(rBR) + 40,
                              "Blue/Yellow composite renders Blue in TL and BR quadrants");
                        check(rTR > 120 && gTR > 120 && bTR < 90 &&
                                  rBL > 120 && gBL > 120 && bBL < 90,
                              "Blue/Yellow composite renders Yellow in TR and BL quadrants");
                        SDL_DestroySurface(surf);
                    }

                    // Also verify rendering with Colorblind Symbols enabled.
                    SDL_SetRenderTarget(renderer_, tmp);
                    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
                    SDL_RenderClear(renderer_);
                    bs.colorblind = true;
                    boardRenderer_.render(boardUi_, assets_, gVis, bs, gv);
                    SDL_Surface* surfCb = SDL_RenderReadPixels(renderer_, nullptr);
                    SDL_SetRenderTarget(renderer_, nullptr);
                    check(surfCb != nullptr, "ReadPixels succeeded for Colorblind Blue/Yellow check");
                    if (surfCb) {
                        Uint8 rTL = 0, gTL = 0, bTL = 0;
                        Uint8 rTR = 0, gTR = 0, bTR = 0;
                        sample(surfCb, 0.28f, 0.25f, rTL, gTL, bTL);
                        sample(surfCb, 0.72f, 0.25f, rTR, gTR, bTR);
                        check(int(bTL) > int(rTL) + 40,
                              "Colorblind Blue/Yellow keeps Blue in TL quadrant");
                        check(rTR > 120 && gTR > 120 && bTR < 90,
                              "Colorblind Blue/Yellow keeps Yellow in TR quadrant");
                        SDL_DestroySurface(surfCb);
                    }
                    SDL_DestroyTexture(tmp);
                }
            }
        }
    }
    // Dynamite removes two-colour balls that contain the row colour.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(0, 0, kind(PieceKind::Dynamite));
        g.debugSet(8, 8, two(2, 6));
        g.debugSet(8, 7, reg(2));
        g.debugSet(8, 6, reg(1));
        g.debugResolve();
        check(g.at(8, 8).empty(), "dynamite removes a matching two-colour ball");
        check(g.at(8, 7).empty(), "dynamite removes a matching regular ball");
        check(!g.at(8, 6).empty(), "dynamite keeps unrelated colours");
        check(g.explosions().size() == 2,
              "only non-row matching balls explode on dynamite clear");
        check(g.dissolves().size() == 5,
              "dynamite row balls use shrink dissolve");
    }
    // A completed row must not disappear until the moving ball arrives.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(0, 1, reg(2));
        g.debugSet(8, 8, reg(1));
        const bool ok = g.move(0, 1, 0, 0);
        check(ok, "deferred move accepted");
        check(g.at(1, 0).kind == PieceKind::Regular, "row stays during move animation");
        check(g.score() == 0, "score waits for arrival");
        g.updateAnimations(g.moveAnim().duration + 0.01f);
        check(g.at(1, 0).empty(), "row clears on arrival");
        check(g.score() == 3, "score applied on arrival");
        check(g.totalRows() == 1 && g.totalBalls() == 5 && g.longestRow() == 5 &&
              g.highestMoveScore() == 3 && g.bestCombo() == 1,
              "statistics track the clear");
        check(g.undo(), "undo after a clear accepted");
        check(g.totalRows() == 0 && g.totalBalls() == 0 && g.longestRow() == 0 &&
              g.highestMoveScore() == 0 && g.bestCombo() == 0,
              "undo restores statistics");
        std::printf("deferred-clear: row survives animation, clears on arrival\n");
    }
    // Undo: a move snapshots the board without consuming a count.
    {
        Game g; g.start(base()); g.debugClearBoard();
        g.debugSet(0, 0, reg(2));
        const int startUndo = g.undoLeft();
        check(g.move(0, 0, 1, 0), "undo test move accepted");
        g.updateAnimations(g.moveAnim().duration + 0.01f);
        check(g.undoLeft() == startUndo, "a move does not consume an undo");
        check(g.undo(), "undo accepted");
        check(g.at(0, 0).kind == PieceKind::Regular && g.at(0, 0).color == 2,
              "undo restores the moved ball");
        check(g.at(1, 0).empty(), "undo clears the destination");
        check(g.undoLeft() == startUndo - 1, "undo consumes one");
        check(!g.undo(), "empty undo stack is rejected");
        check(g.undoLeft() == startUndo - 1,
              "failed undo does not consume a count");
    }

    // The schedule advances on clears too; a clear does not refill the queue.
    {
        LevelData regular;
        regular.startBalls = 0;
        regular.minimumRowSize = 5;
        regular.regularColors = 7;
        regular.startNewBallsPerMove = 2;
        regular.increaseNMoves = 25;
        regular.startStepsToNextBallIncrease = 10;
        regular.startNextStepsToNextBallIncrease = 10;

        Game g;
        g.start(regular);
        check(g.preview().size() == 2, "fresh Regular preview = 2");

        for (int i = 0; i < 11; ++i) {
            g.debugClearBoard();
            for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
            g.debugSet(0, 1, reg(2));
            g.debugSet(8, 8, reg(1));
            const bool ok = g.move(0, 1, 0, 0);
            check(ok, "schedule clear move accepted");
            g.updateAnimations(g.moveAnim().duration + 0.01f);
        }
        check(g.preview().size() == 2, "clears do not refill the queue");
        check(g.nextNewBalls() == 3, "clears advance the schedule");
    }

    // Sound-event contract.
    {
        LevelData l;
        l.startBalls = 0;
        l.minimumRowSize = 5;
        l.regularColors = 7;
        l.startNewBallsPerMove = 2;
        l.increaseNMoves = 25;
        l.startStepsToNextBallIncrease = 10;
        l.startNextStepsToNextBallIncrease = 10;

        auto countEvents = [](const std::vector<Game::Event>& ev, int& spawns, int& clears) {
            for (Game::Event e : ev) {
                if (e == Game::Event::Spawn) ++spawns;
                if (e == Game::Event::Clear) ++clears;
            }
        };

        Game g;
        g.start(l);
        g.debugClearBoard();
        g.debugSet(0, 0, reg(2));
        g.debugSet(8, 8, reg(1));
        g.takeEvents();
        check(g.move(0, 0, 1, 0), "clean move accepted");
        g.updateAnimations(g.moveAnim().duration + 0.01f);
        int spawns = 0;
        int clears = 0;
        countEvents(g.takeEvents(), spawns, clears);
        check(spawns == 1, "clean move emits one Spawn");
        check(clears == 0, "clean move emits no Clear");

        g.debugClearBoard();
        for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(0, 1, reg(2));
        g.debugSet(8, 8, reg(1));
        g.takeEvents();
        check(g.move(0, 1, 0, 0), "clear move accepted");
        g.updateAnimations(g.moveAnim().duration + 0.01f);
        spawns = clears = 0;
        countEvents(g.takeEvents(), spawns, clears);
        check(clears == 1, "one dissolved structure emits one Clear");
        check(spawns == 0, "clear move does not inject");
    }

    // Mutually exclusive Dynamite Explosion vs Clear audio event contract (0x004a2a7c).
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(0, 0, kind(PieceKind::Dynamite));
        g.debugSet(8, 8, reg(2));
        g.takeEvents();
        g.debugResolve();
        int clears = 0, explosions = 0;
        for (Game::Event e : g.takeEvents()) {
            if (e == Game::Event::Clear) ++clears;
            if (e == Game::Event::Explosion) ++explosions;
        }
        check(explosions == 1, "dynamite clear emits Explosion");
        check(clears == 0, "dynamite clear does not also emit Clear");
    }

    // TimeoutWarning fires once per second strictly for timeLeft in 1..10 (0x004a1238).
    {
        LevelData l = base();
        l.timeBased = true;
        l.startTimeLeft = 12;
        Game g; g.start(l); g.debugClearBoard();
        g.debugSet(0, 0, reg(1));
        g.takeEvents();
        auto countTimeout = [&](const std::vector<Game::Event>& ev) {
            int n = 0;
            for (Game::Event e : ev) if (e == Game::Event::TimeoutWarning) ++n;
            return n;
        };
        g.tick(1.0f);
        check(g.timeLeft() == 11 && countTimeout(g.takeEvents()) == 0,
              "no TimeoutWarning at 11s");
        g.tick(1.0f);
        check(g.timeLeft() == 10 && countTimeout(g.takeEvents()) == 1,
              "TimeoutWarning emitted at 10s");
        g.tick(1.0f);
        check(g.timeLeft() == 9 && countTimeout(g.takeEvents()) == 1,
              "TimeoutWarning emitted at 9s");
    }

    // Propeller full N -> S -> W -> E scan order, multi-fan turn, and slide cascade clear.
    {
        LevelData l = base();
        l.startNewBallsPerMove = 0;
        Game g; g.start(l); g.debugClearBoard();
        g.debugSet(4, 4, kind(PieceKind::Propeller));
        g.debugSet(4, 3, reg(1)); // N
        g.debugSet(4, 5, reg(2)); // S
        g.debugSet(3, 4, reg(3)); // W
        g.debugSet(5, 4, reg(4)); // E
        g.debugSet(0, 8, reg(5));
        check(g.move(0, 8, 1, 8), "NSWE fan test move accepted");
        g.updateAnimations(g.moveAnim().duration + 0.01f);
        check(g.at(4, 0).color == 1 && g.at(4, 5).color == 2, "fan blows N first");
        g.updateAnimations(0.35f);
        check(g.at(4, 8).color == 2 && g.at(3, 4).color == 3, "fan blows S second");
        g.updateAnimations(0.35f);
        check(g.at(0, 4).color == 3 && g.at(5, 4).color == 4, "fan blows W third");
        for (int s = 0; s < 30 && g.isBusy(); ++s) g.updateAnimations(0.1f);
        check(g.at(8, 4).color == 4, "fan blows E fourth");

        // Multi-fan turn + slide-induced cascade clear skips post-move spawn.
        LevelData l2 = base();
        l2.startNewBallsPerMove = 2;
        Game g2; g2.start(l2); g2.debugClearBoard();
        g2.debugSet(0, 0, kind(PieceKind::Propeller));
        g2.debugSet(0, 2, reg(1));
        g2.debugSet(2, 4, kind(PieceKind::Propeller));
        g2.debugSet(4, 4, reg(2));
        for (int y = 0; y < 4; ++y) g2.debugSet(8, y, reg(2));
        g2.debugSet(6, 8, reg(5));
        g2.takeEvents();
        check(g2.move(6, 8, 7, 8), "multi-fan cascade move accepted");
        for (int s = 0; s < 50 && g2.isBusy(); ++s) g2.updateAnimations(0.1f);
        int spawns = 0;
        for (Game::Event e : g2.takeEvents()) if (e == Game::Event::Spawn) ++spawns;
        check(g2.at(0, 8).color == 1, "first fan blows ball to (0,8)");
        check(g2.at(8, 4).empty() && g2.at(8, 0).empty(), "second fan slide cascades a 5-row clear");
        check(g2.score() == 3, "fan cascade scores 3 points");
        check(spawns == 0, "fan cascade clear skips post-move spawn");
    }

    // TBallFactory board cap: at most 2 propellers on board; deterministic RNG preserved.
    {
        LevelData lNoProp = base();
        lNoProp.startBalls = 0;
        lNoProp.startNewBallsPerMove = 6;
        lNoProp.regularColors = 6;
        LevelData lProp = lNoProp;
        lProp.propellerProb = 10;

        auto runCapTest = [&](uint32_t seed) {
            Game g;
            g.setSeed(seed);
            g.start(lNoProp);
            g.debugSetLevel(lProp);
            g.debugClearBoard();
            g.debugSet(0, 0, kind(PieceKind::Propeller));
            g.debugSet(1, 0, kind(PieceKind::Propeller));
            g.debugSet(0, 8, reg(1));
            g.move(0, 8, 1, 8);
            for (int s = 0; s < 50 && g.isBusy(); ++s) g.updateAnimations(0.1f);
            int previewProps = 0;
            for (const Piece& p : g.preview()) if (p.kind == PieceKind::Propeller) ++previewProps;
            check(previewProps == 0, "TBallFactory rejects propellers when 2 are on board");
            return g.preview();
        };
        const auto pA = runCapTest(0x55AA1234u);
        const auto pB = runCapTest(0x55AA1234u);
        bool same = pA.size() == pB.size();
        for (size_t i = 0; same && i < pA.size(); ++i) {
            same = (pA[i].kind == pB[i].kind && pA[i].color == pB[i].color);
        }
        check(same, "TBallFactory rejection loop preserves deterministic GameRng");
    }

    // EndMove comboHist timing, ScorePopup basePoints/combo, ALGAME 5 save/load, undo, and legacy ALGAME 3/4 load.
    {
        LevelData l = base();
        l.startNewBallsPerMove = 0;
        Game g; g.start(l); g.debugClearBoard();
        for (int x = 0; x < 4; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(4, 1, reg(2));
        for (int x = 0; x < 4; ++x) g.debugSet(x, 3, reg(1));
        g.debugSet(4, 4, reg(1));
        g.debugSet(7, 8, reg(3));

        check(g.move(4, 1, 4, 0), "combo move 1 accepted");
        for (int s = 0; s < 30 && g.isBusy(); ++s) g.updateAnimations(0.1f);
        check(g.combo() == 1 && g.comboHistogram()[1] == 0, "move 1 clear does not log comboHist");

        check(g.move(4, 4, 4, 3), "combo move 2 accepted");
        g.updateAnimations(g.moveAnim().duration + 0.01f);
        check(g.combo() == 2 && g.comboHistogram()[2] == 0,
              "EndMove defers comboHist[2] while streak is still active");
        check(!g.scorePopups().empty() &&
                  g.scorePopups().back().basePoints == 3 &&
                  g.scorePopups().back().combo == 2 &&
                  g.scorePopups().back().points == 6,
              "ScorePopup records basePoints=3 and combo=2 on x2 move");
        g.updateAnimations(1.20f);
        check(!g.scorePopups().empty(),
              "ScorePopup stays active mid-float at 1.20s (~2.005s float duration)");
        g.updateAnimations(0.90f);
        check(g.scorePopups().empty(),
              "ScorePopup expires after 2.005s float duration");
        for (int s = 0; s < 30 && g.isBusy(); ++s) g.updateAnimations(0.1f);

        std::ostringstream oss;
        check(g.saveState(oss), "ALGAME 6 saveState succeeds");
        const std::string savedV6 = oss.str();
        check(savedV6.rfind("ALGAME 6\n", 0) == 0, "saveState writes ALGAME 6 header");

        Game reloaded;
        reloaded.start(l);
        std::istringstream iss(savedV6);
        check(reloaded.loadState(iss), "ALGAME 6 loadState succeeds");
        check(reloaded.combo() == 2 && reloaded.comboHistogram()[2] == 0,
              "ALGAME 6 preserves active combo streak");

        check(reloaded.move(7, 8, 8, 8), "non-clearing move ends combo streak");
        for (int s = 0; s < 30 && reloaded.isBusy(); ++s) reloaded.updateAnimations(0.1f);
        check(reloaded.combo() == 0 && reloaded.comboHistogram()[2] == 1,
              "EndMove records comboHist[2] on streak-ending non-clear");
        check(reloaded.undo(), "undo streak-ending move succeeds");
        check(reloaded.combo() == 2 && reloaded.comboHistogram()[2] == 0,
              "undo restores combo streak and comboHist[2]=0");

        auto makeLegacyFixture = [](int ver) {
            std::ostringstream out;
            out << "ALGAME " << ver << "\n";
            out << "15 2 4 100 5 0 2 2 0 0 42 2 10 5 2 9\n";
            if (ver >= 4) {
                out << "rowhist 0 0 0 0 0 2 0 0 0 0\n";
                out << "comboHist";
                for (int i = 0; i < 33; ++i) out << ' ' << (i == 2 ? 1 : 0);
                out << "\n";
            }
            out << "board\n";
            for (int i = 0; i < 81; ++i) out << "0 -1 -1 1\n";
            out << "preview 0\nundo 0\nrng 12345\nclock 0 0\n";
            if (ver >= 5) out << "comboCleared 0\n";
            return out.str();
        };
        Game g3; g3.start(l);
        std::istringstream in3(makeLegacyFixture(3));
        check(g3.loadState(in3) && g3.score() == 15 && g3.combo() == 2,
              "legacy ALGAME 3 loads cleanly");
        Game g4; g4.start(l);
        std::istringstream in4(makeLegacyFixture(4));
        check(g4.loadState(in4) && g4.rowLengthHistogram()[5] == 2 && g4.comboHistogram()[2] == 1,
              "legacy ALGAME 4 loads histograms cleanly");
        Game g5; g5.start(l);
        std::istringstream in5(makeLegacyFixture(5));
        check(g5.loadState(in5) && g5.score() == 15 && g5.combo() == 2,
              "legacy ALGAME 5 loads cleanly");
    }

    // CustomLevelConfig DFM bounds & HintManager 15-click DragMove trigger / drag reset.
    {
        CustomLevelConfig cfg;
        cfg.startBalls = 999;
        cfg.minimumRowSize = 1;
        cfg.startNewBallsPerMove = 99;
        cfg.increaseNMoves = -5;
        cfg.regularColors = 2;
        cfg.startUndo = 99999;
        cfg.propellerProb = 50;
        cfg.jokerProb = -3;
        cfg.clamp();
        check(cfg.startBalls == 70 && cfg.minimumRowSize == 4 &&
                  cfg.startNewBallsPerMove == 6 && cfg.increaseNMoves == 0 &&
                  cfg.regularColors == 6 && cfg.startUndo == 10000 &&
                  cfg.propellerProb == 10 && cfg.jokerProb == 0,
              "CustomLevelConfig::clamp enforces exact DFM bounds");

        HintManager hm;
        hm.setEnabled(true);
        hm.setShownMask(0);
        for (int i = 0; i < 14; ++i) hm.recordClickMove();
        check(!hm.hasPendingOffer() && hm.clickOnlyMoves() == 14,
              "14 click moves do not trigger DragMove hint yet");
        hm.recordDragMove();
        check(hm.clickOnlyMoves() == 0 && !hm.hasPendingOffer(),
              "drag move resets consecutive click counter");
        for (int i = 0; i < 15; ++i) hm.recordClickMove();
        check(hm.pendingHint().has_value() && *hm.pendingHint() == HintId::DragMove,
              "15 consecutive click moves trigger DragMove hint");

        // Viewing a hint once permanently suppresses it across sessions and disk reloads.
        hm.resetForNewSession();
        hm.setShownMask(0);
        check(hm.offer(HintId::Joker), "unviewed Joker hint offers in bubble");
        check(hm.openOfferedHint(), "opening offered Joker hint succeeds");
        hm.closeOpenHint(false);
        check(!hm.offer(HintId::Joker) && !hm.hasPendingOffer(),
              "viewed hint does not reappear in same session");
        hm.resetForNewSession();
        check(!hm.offer(HintId::Joker) && !hm.hasPendingOffer(),
              "viewed hint does not reappear after new game session reset");
        check(hm.offer(HintId::Magnet), "other unviewed hints still offer normally");

        const std::string hintTmpDir = "/tmp/al_hints_test_prefs";
        UserSettings hintOut;
        hm.writeToSettings(hintOut);
        int hintLvl = 2;
        check(Persistence::saveSettings(hintTmpDir, hintOut, hintLvl),
              "saveSettings persists viewed hint mask to disk");
        UserSettings hintIn;
        check(Persistence::loadSettings(hintTmpDir, hintIn, hintLvl),
              "loadSettings reads persisted viewed hint mask");
        HintManager hmReloaded;
        hmReloaded.syncFromSettings(hintIn);
        check(!hmReloaded.offer(HintId::Joker) && hmReloaded.offer(HintId::Combo),
              "persisted viewed hint stays suppressed across restart while unviewed hints offer");
        std::error_code hec;
        std::filesystem::remove_all(hintTmpDir, hec);

        if (assets_.hasOriginalArt()) {
            for (int hi = 0; hi < static_cast<int>(HintId::Count); ++hi) {
                const HintContent& hc = HintManager::content(static_cast<HintId>(hi));
                const Texture* tex = assets_.hintImage(hc.imageKey);
                const Sprite spr = assets_.hintSprite(hc.imageKey);
                const bool hasVis = (tex && tex->tex && tex->w > 0 && tex->h > 0) ||
                                    (spr.valid && assets_.textureFor(spr));
                const std::string msg = std::string("hint visual loaded for ") + hc.imageKey;
                check(hasVis, msg.c_str());
            }
        }
    }

    // Transformed .als scaling & UI scaling sanity checks.
    {
        if (assets_.hasOriginalArt()) {
            const float expected = (assets_.layout().sizeSet == 1) ? 0.454f
                                 : (assets_.layout().sizeSet == 2) ? 0.717f
                                                                   : 1.0f;
            check(std::abs(assets_.layout().timeBewellScale - expected) < 0.01f,
                  "timeBewellScale matches .als transformedres scale");
        }
        const float us = uiScale();
        check(us >= 0.60f && us <= 3.0f, "uiScale stays within [0.60, 3.0]");
    }

    // Regression tests for authentic core/persistence/crypto edge cases.
    {
        // TwoColor anchored walk does not bridge across mismatched halves:
        // reg(2) + two(2, 5) + two(5, 6) + reg(6) x2 has only 2 of color 2 and 3 of color 6/5.
        Game g;
        g.start(base());
        g.debugClearBoard();
        g.debugSet(0, 0, reg(2));
        g.debugSet(1, 0, two(2, 5));
        g.debugSet(2, 0, two(5, 6));
        g.debugSet(3, 0, reg(6));
        g.debugSet(4, 0, reg(6));
        g.debugResolve();
        check(g.score() == 0 && !g.at(0, 0).empty(),
              "TwoColor walk does not bridge mismatched colors");

        // 4 orthogonal balls in a row score 3 points (baseScore(4, false) == 3).
        LevelData l4 = base();
        l4.minimumRowSize = 4;
        Game g4;
        g4.start(l4);
        g4.debugClearBoard();
        for (int x = 0; x < 4; ++x) g4.debugSet(x, 0, reg(2));
        g4.debugResolve();
        check(g4.score() == 3, "4-ball orthogonal clear scores 3 base points");
    }

    // EndMove increments before spawning and NaN/Inf dt is ignored safely.
    {
        LevelData l = base();
        l.startBalls = 0;
        l.startNewBallsPerMove = 3;
        l.increaseNMoves = 2;
        l.startStepsToNextBallIncrease = 0;
        l.startNextStepsToNextBallIncrease = 0;
        Game g;
        g.setSeed(99);
        g.start(l);
        g.debugClearBoard();
        g.debugSet(0, 0, reg(1));
        g.debugSet(8, 8, reg(2));
        check(g.move(0, 0, 1, 0), "move 1 accepted");
        g.updateAnimations(1.0f);
        g.tick(1.0f);
        check(g.moves() == 1 && g.nextNewBalls() == 3 && g.preview().size() == 3,
              "move 1 keeps 3 spawn");
        check(g.move(1, 0, 0, 0), "move 2 accepted");
        g.updateAnimations(1.0f);
        g.tick(1.0f);
        check(g.moves() == 2 && g.nextNewBalls() == 4 && g.preview().size() == 4,
              "EndMove updates schedule before move 2 spawning");

        g.tick(std::numeric_limits<float>::infinity());
        g.tick(std::numeric_limits<float>::quiet_NaN());
        check(!g.gameOver(), "NaN/Inf dt safely ignored by Game::tick");
    }

    // Intersecting L-cross removes Hourglass once (+15s delta vs control, single Hourglass event).
    {
        LevelData tl = base();
        tl.timeBased = true;
        tl.startTimeLeft = 30;
        tl.currentTimeLeft = 30;
        Game gHg;
        gHg.start(tl);
        gHg.debugClearBoard();
        for (int x = 1; x < 5; ++x) gHg.debugSet(x, 0, reg(3));
        for (int y = 1; y < 5; ++y) gHg.debugSet(0, y, reg(3));
        gHg.debugSet(0, 0, kind(PieceKind::Hourglass));
        gHg.takeEvents();
        gHg.debugResolve();
        int hgEvents = 0;
        for (Game::Event e : gHg.takeEvents()) {
            if (e == Game::Event::Hourglass) ++hgEvents;
        }
        Game gCtrl;
        gCtrl.start(tl);
        gCtrl.debugClearBoard();
        for (int x = 1; x < 5; ++x) gCtrl.debugSet(x, 0, reg(3));
        for (int y = 1; y < 5; ++y) gCtrl.debugSet(0, y, reg(3));
        gCtrl.debugSet(0, 0, reg(3));
        gCtrl.debugResolve();
        check(hgEvents == 1, "L-cross intersecting Hourglass fires once");
        check((gHg.timeLeft() - gCtrl.timeLeft()) == 15,
              "L-cross Hourglass adds +15s once");
    }

    // Undo save/load works when startUndo == 100 and corrupt load rolls back atomically.
    {
        LevelData l = base();
        l.startUndo = 100;
        l.currentUndo = 100;
        l.startBalls = 0;
        Game saved;
        saved.setSeed(42);
        saved.start(l);
        saved.debugClearBoard();
        saved.debugSet(0, 0, reg(1));
        saved.debugSet(8, 8, reg(2));
        check(saved.move(0, 0, 1, 0), "undoable move executed");
        saved.updateAnimations(1.0f);
        saved.tick(1.0f);
        std::stringstream ss;
        check(saved.saveState(ss), "saveState succeeds with undo stack");

        Game target;
        target.start(base());
        target.debugSet(0, 0, reg(4));
        std::istringstream bad("CORRUPT_HEADER\n");
        check(!target.loadState(bad), "corrupt saveState rejected");
        check(!target.at(0, 0).empty(), "failed loadState leaves destination untouched");

        Game restored;
        std::istringstream good(ss.str());
        check(restored.loadState(good), "loadState restores 100-undo game");
        check(restored.canUndo(), "restored game reports canUndo=true");
        check(restored.undo(), "restored game can undo");
        check(!restored.canUndo(), "canUndo=false when undoStack is empty even if undoLeft>0");

        LevelData l0 = base();
        l0.startUndo = 0;
        l0.currentUndo = 0;
        l0.startBalls = 0;
        Game g0;
        g0.start(l0);
        g0.debugClearBoard();
        g0.debugSet(0, 0, reg(1));
        g0.debugSet(8, 8, reg(2));
        check(g0.move(0, 0, 1, 0), "0-undo move executes");
        g0.updateAnimations(1.0f);
        g0.tick(1.0f);
        check(!g0.canUndo() && !g0.undo(), "startUndo=0 keeps canUndo=false and rejects undo");
    }

    // decryptFpl rejects truncated/corrupted padding and accepts valid round-trip.
    {
        const std::vector<uint8_t> plain = {'h', 'e', 'l', 'l', 'o'};
        const std::vector<uint8_t> enc = encryptFpl(plain);
        check(decryptFpl(enc) == plain, "encryptFpl/decryptFpl round-trip");
        std::vector<uint8_t> badPrefix = enc;
        badPrefix[0] = 'x';
        check(decryptFpl(badPrefix).empty(), "decryptFpl rejects bad prefix");
        std::vector<uint8_t> truncated = enc;
        truncated.pop_back();
        check(decryptFpl(truncated).empty(), "decryptFpl rejects truncated ciphertext");
    }

    // Asset pack discovery and default layout scale checks.
    {
        AlsLayout def;
        check(!def.isHdPack(), "default AlsLayout is not HD");
        def.sheetScaleX = 2.0f;
        def.sheetScaleY = 2.0f;
        check(def.isHdPack(), "2x AlsLayout reports isHdPack()");
        const std::vector<AssetPackInfo> packs = Persistence::discoverAssetPacks(dataDir_);
        if (!dataDir_.empty()) {
            check(!packs.empty(), "discoverAssetPacks finds active dataDir pack");
        }
    }

    // Authentic RNG continuity, GetRandomFreeHandle parity, Magnet joker, and Custom presets/tickboxes.
    {
        // 1. Consecutive Game::start calls advance RNG continuously without reseeding.
        LevelData regLvl = base();
        regLvl.startBalls = 5;
        Game gSeq;
        gSeq.setSeed(54321);
        gSeq.start(regLvl);
        auto gameSig = [](const Game& g, bool& handlesValid) {
            std::string sig;
            for (const Piece& p : g.preview()) {
                if (p.handle < 250 || p.handle >= 1999) handlesValid = false;
                sig += char('0' + int(p.kind));
                sig += ':';
                sig += std::to_string(p.color);
                sig += ',';
            }
            sig += '|';
            for (int y = 0; y < Game::N; ++y) {
                for (int x = 0; x < Game::N; ++x) {
                    const Piece& bp = g.at(x, y);
                    sig += char('0' + int(bp.kind));
                    if (!bp.empty() && (bp.handle < 250 || bp.handle >= 1999)) handlesValid = false;
                }
            }
            return sig;
        };
        bool handles1 = !gSeq.preview().empty();
        const std::string firstSig = gameSig(gSeq, handles1);
        check(handles1, "GetRandomFreeHandle assigns handles in [250, 1998]");
        gSeq.start(regLvl);
        bool handles2 = !gSeq.preview().empty();
        const std::string secondSig = gameSig(gSeq, handles2);
        check(handles2 && secondSig != firstSig,
              "StartNewGame continues RNG sequence without reseeding");

        // 2. Magnet piece rules: movable wildcard, board cap = 2, cardinal ray pull + match clear.
        Piece mag = kind(PieceKind::Magnet);
        check(mag.movable() && mag.wildcard(), "Magnet is movable and wildcard");

        LevelData ml = base();
        ml.startBalls = 0;
        ml.startNewBallsPerMove = 3;
        ml.magnetProb = 100;
        Game gMag;
        gMag.setSeed(101);
        gMag.start(ml);
        gMag.debugClearBoard();
        gMag.debugSet(0, 0, mag);
        gMag.debugSet(1, 0, mag);
        gMag.debugSet(8, 8, reg(1));
        check(gMag.move(8, 8, 8, 7), "move with 2 Magnets on board accepted");
        gMag.updateAnimations(1.0f);
        gMag.updateAnimations(1.0f);
        int magBoard = 0;
        for (int y = 0; y < Game::N; ++y) {
            for (int x = 0; x < Game::N; ++x) {
                if (gMag.at(x, y).kind == PieceKind::Magnet) ++magBoard;
            }
        }
        int magPreview = 0;
        for (const Piece& p : gMag.preview()) {
            if (p.kind == PieceKind::Magnet) ++magPreview;
        }
        check(magBoard >= 2 && magPreview == 0, "Magnet cap blocks new Magnet rolls when >= 2 on board");

        // Magnet pulls nearest ball along N/S/W/E ray across open gap and dissolves completed line.
        LevelData ml2 = base();
        ml2.startBalls = 0;
        ml2.startNewBallsPerMove = 0;
        Game gPull;
        gPull.start(ml2);
        gPull.debugClearBoard();
        // Put 3 red balls at (4,0), (4,1), (4,2), a red ball to pull at (4,7), and red/anchor at (4,8).
        // Move Magnet from (0,4) to (4,4): post-move magnet pulls (4,7) up to (4,5)? Wait:
        // Put red balls at (4,1),(4,2),(4,3),(4,6) and blue at (8,8), move Magnet to (4,4):
        // North (4,3) is already adjacent -> skips; South skips (4,5) empty -> pulls (4,6) to (4,5)!
        // Resulting vertical column: (4,1),(4,2),(4,3),(4,4=Magnet),(4,5=red) = 5-in-a-row!
        gPull.debugSet(4, 1, reg(2));
        gPull.debugSet(4, 2, reg(2));
        gPull.debugSet(4, 3, reg(2));
        gPull.debugSet(4, 6, reg(2));
        gPull.debugSet(0, 4, mag);
        gPull.debugSet(8, 8, reg(1));
        gPull.takeEvents();
        check(gPull.move(0, 4, 4, 4), "Magnet can move cleanly across open path");
        gPull.updateAnimations(1.0f);
        gPull.updateAnimations(1.0f);
        bool sawMagnetEv = false;
        for (Game::Event ev : gPull.takeEvents()) {
            if (ev == Game::Event::Magnet) sawMagnetEv = true;
        }
        check(sawMagnetEv, "Magnet emits Event::Magnet on pull");
        check(gPull.at(4, 6).empty() && gPull.at(4, 5).empty() && gPull.at(4, 4).empty() &&
                  gPull.score() > 0,
              "Magnet pulls remote ball adjacent and completes/dissolves 5-ball line");

        // Magnet must not pull an immovable Fan (or pull through a Fan), skipping to the next ray.
        Game gFanBlock;
        gFanBlock.start(ml2);
        gFanBlock.debugClearBoard();
        gFanBlock.debugSet(4, 1, kind(PieceKind::Propeller)); // Fan North of (4,4)
        gFanBlock.debugSet(4, 0, reg(2));                     // Ball behind Fan (must not pass through)
        gFanBlock.debugSet(4, 5, reg(4));                     // Adjacent South ball (blocks Fan blow & skipped by Magnet)
        gFanBlock.debugSet(1, 4, reg(3));                     // Ball West of (4,4) across open gap
        gFanBlock.debugSet(5, 4, mag);
        gFanBlock.takeEvents();
        check(gFanBlock.move(5, 4, 4, 4), "Magnet moves to (4,4) near Fan");
        gFanBlock.updateAnimations(1.0f);
        gFanBlock.updateAnimations(1.0f);
        check(gFanBlock.at(4, 1).kind == PieceKind::Propeller &&
                  gFanBlock.at(4, 0).kind == PieceKind::Regular &&
                  gFanBlock.at(4, 0).color == 2 &&
                  gFanBlock.at(3, 4).kind == PieceKind::Regular &&
                  gFanBlock.at(3, 4).color == 3 &&
                  gFanBlock.at(1, 4).empty(),
              "Magnet does not move Fan (or pull behind it) and pulls next movable ball instead");

        // 3. CustomLevelConfig presets, tickboxes, and settings round-trip.
        const LevelData timePreset = defaultLevelData(7);
        CustomLevelConfig cfg = CustomLevelConfig::fromLevelData(timePreset);
        check(cfg.startTimeLeft == 150 && cfg.enableHourglass && cfg.hourglassProb == 10 &&
                  !cfg.enableMagnet && cfg.magnetProb == 0,
              "CustomLevelConfig::fromLevelData loads Time Based preset fields");
        cfg.enablePropeller = false;
        cfg.propellerProb = 5;
        cfg.enableMagnet = true;
        cfg.magnetProb = 7;
        const LevelData applied = cfg.toLevelData(defaultLevelData(6));
        check(applied.timeBased && applied.startTimeLeft == 150 &&
                  applied.propellerProb == 0 && applied.magnetProb == 7,
              "CustomLevelConfig::toLevelData honors tickboxes and time limit");

        const std::string tmpDir = "/tmp/al_rules_test_prefs";
        Persistence::clearSession(tmpDir);
        UserSettings sOut;
        sOut.custom = cfg;
        int lvlOut = 6;
        check(Persistence::saveSettings(tmpDir, sOut, lvlOut), "saveSettings writes custom tickboxes");
        UserSettings sIn;
        int lvlIn = 2;
        check(Persistence::loadSettings(tmpDir, sIn, lvlIn), "loadSettings reads custom tickboxes");
        check(!sIn.custom.enablePropeller && sIn.custom.propellerProb == 5 &&
                  sIn.custom.enableMagnet && sIn.custom.magnetProb == 7 &&
                  sIn.custom.startTimeLeft == 150 && sIn.custom.enableHourglass,
              "CustomLevelConfig tickboxes and remembered weights round-trip cleanly");
        std::error_code ec;
        std::filesystem::remove_all(tmpDir, ec);
    }

    if (failures == 0) std::printf("rules-test OK\n");
    return failures == 0 ? 0 : 1;
}

int App::layoutTest() {
    persistOnExit_ = false;
    int failures = 0;
    auto check = [&](bool cond, const char* msg) {
        if (!cond) {
            std::fprintf(stderr, "layout FAIL: %s\n", msg);
            ++failures;
        }
    };

    struct DeviceCase {
        const char* name;
        float w, h, dp;
        Insets insets;
        bool touch;
    };
    const DeviceCase cases[] = {
        {"phone-portrait", 1080.0f, 2400.0f, 2.625f, {0.0f, 96.0f, 0.0f, 63.0f}, true},
        {"phone-landscape", 2400.0f, 1080.0f, 2.625f, {96.0f, 0.0f, 63.0f, 42.0f}, true},
        {"small-phone", 720.0f, 1600.0f, 2.0f, {0.0f, 56.0f, 0.0f, 40.0f}, true},
        {"tablet-landscape", 2560.0f, 1600.0f, 2.0f, {0.0f, 48.0f, 0.0f, 32.0f}, true},
        {"tablet-portrait", 1600.0f, 2560.0f, 2.0f, {0.0f, 48.0f, 0.0f, 32.0f}, true},
        {"tablet-4x3", 2048.0f, 1536.0f, 2.0f, {0.0f, 40.0f, 0.0f, 28.0f}, true},
        {"split-screen", 1080.0f, 1200.0f, 2.625f, {0.0f, 0.0f, 0.0f, 0.0f}, true},
        {"desktop-baked", 1273.0f, 890.0f, 1.0f, {0.0f, 0.0f, 0.0f, 0.0f}, false},
    };

    const AlsLayout& L = assets_.layout();
    auto rectsOverlap = [](const SDL_FRect& a, const SDL_FRect& b) {
        if (a.w <= 0.0f || a.h <= 0.0f || b.w <= 0.0f || b.h <= 0.0f) return false;
        return a.x < b.x + b.w - 0.5f && a.x + a.w > b.x + 0.5f &&
               a.y < b.y + b.h - 0.5f && a.y + a.h > b.y + 0.5f;
    };

    for (const DeviceCase& dc : cases) {
        for (int tb = 0; tb < 2; ++tb) {
            const bool timeBased = (tb == 1);
            ViewInputs vin;
            vin.screenW = dc.w;
            vin.screenH = dc.h;
            vin.dp = dc.dp;
            vin.insets = dc.insets;
            vin.touchUi = dc.touch;
            const GameView v = computeGameView(L, timeBased, vin);

            char label[128];
            std::snprintf(label, sizeof(label), "%s(%s)", dc.name, timeBased ? "timed" : "untimed");

            // 1. All 81 board cells round-trip through cellAt.
            bool cellsOk = true;
            for (int y = 0; y < Game::N && cellsOk; ++y) {
                for (int x = 0; x < Game::N; ++x) {
                    const SDL_FPoint c = v.cellCenter(x, y);
                    int gx = -1, gy = -1;
                    if (!v.cellAt(c.x, c.y, gx, gy) || gx != x || gy != y) {
                        cellsOk = false;
                        break;
                    }
                }
            }
            check(cellsOk, (std::string(label) + ": all 81 cells round-trip").c_str());

            if (!dc.touch) {
                check(v.kind == ViewKind::Baked, (std::string(label) + ": Baked kind").c_str());
                check(v.canvasW == L.backgroundW && v.canvasH == L.backgroundH,
                      (std::string(label) + ": Baked canvas matches AlsLayout").c_str());
                check(int(v.boardRect.x) == L.boardX && int(v.boardRect.y) == L.boardY,
                      (std::string(label) + ": Baked board matches AlsLayout").c_str());
                continue;
            }

            const float scale = std::min(dc.w / float(v.canvasW), dc.h / float(v.canvasH));
            const float scrAsp = dc.w / dc.h;
            const float canAsp = float(v.canvasW) / float(v.canvasH);
            check(std::abs(canAsp - scrAsp) / scrAsp <= 0.015f,
                  (std::string(label) + ": canvas aspect matches screen aspect").c_str());

            const float safeMinX = dc.insets.left / scale - 0.5f;
            const float safeMinY = dc.insets.top / scale - 0.5f;
            const float safeMaxX = float(v.canvasW) - dc.insets.right / scale + 0.5f;
            const float safeMaxY = float(v.canvasH) - dc.insets.bottom / scale + 0.5f;

            auto checkSafe = [&](const SDL_FRect& r, const char* what) {
                if (r.w <= 0.0f || r.h <= 0.0f) return;
                const bool ok = r.x >= safeMinX && r.y >= safeMinY &&
                                r.x + r.w <= safeMaxX && r.y + r.h <= safeMaxY;
                check(ok, (std::string(label) + ": " + what + " inside safe area").c_str());
            };
            auto checkTouchSize = [&](const SDL_FRect& r, const char* what) {
                const float dpW = r.w * scale / dc.dp;
                const float dpH = r.h * scale / dc.dp;
                check(dpW >= 47.5f && dpH >= 47.5f,
                      (std::string(label) + ": " + what + " >= 48dp").c_str());
            };

            checkSafe(v.bezelDst, "bezel");
            checkSafe(v.boardRect, "board");
            checkSafe(v.scorePlate, "scorePlate");
            if (timeBased) checkSafe(v.timePlate, "timePlate");
            checkSafe(v.previewPlate, "previewPlate");
            checkSafe(v.soundBtn, "soundBtn");
            checkSafe(v.musicBtn, "musicBtn");
            checkSafe(v.undoBtn, "undoBtn");
            checkSafe(v.newBtn, "newBtn");
            checkSafe(v.menuBtn, "menuBtn");

            checkTouchSize(v.soundBtn, "soundBtn");
            checkTouchSize(v.musicBtn, "musicBtn");
            checkTouchSize(v.undoBtn, "undoBtn");
            checkTouchSize(v.newBtn, "newBtn");
            checkTouchSize(v.menuBtn, "menuBtn");

            const SDL_FRect rects[] = {
                v.bezelDst, v.scorePlate,
                timeBased ? v.timePlate : SDL_FRect{0, 0, 0, 0},
                v.previewPlate, v.soundBtn, v.musicBtn, v.undoBtn, v.newBtn, v.menuBtn
            };
            bool noOverlap = true;
            for (size_t i = 0; i < sizeof(rects) / sizeof(rects[0]); ++i) {
                for (size_t j = i + 1; j < sizeof(rects) / sizeof(rects[0]); ++j) {
                    if (rectsOverlap(rects[i], rects[j])) noOverlap = false;
                }
            }
            check(noOverlap, (std::string(label) + ": no HUD/button overlaps").c_str());
        }
    }

    if (failures == 0) std::printf("layout-test OK\n");
    return failures == 0 ? 0 : 1;
}

int App::selfTest() {
    persistOnExit_ = false;
    int failures = 0;
    for (const LevelData& level : levels_) {
        Game game;
        game.setSeed(0x12345678u + uint32_t(level.handle));
        game.start(level);

        bool pathsOk = true;
        for (int fy = 0; fy < Game::N; ++fy) {
            for (int fx = 0; fx < Game::N; ++fx) {
                if (!game.at(fx, fy).movable()) continue;
                for (int ty = 0; ty < Game::N; ++ty) {
                    for (int tx = 0; tx < Game::N; ++tx) {
                        if (tx == fx && ty == fy) continue;
                        if (!game.at(tx, ty).empty()) continue;
                        const std::vector<Cell> path = game.findPath(fx, fy, tx, ty);
                        if (path.empty()) continue;
                        if (path.front().x != fx || path.front().y != fy ||
                            path.back().x != tx || path.back().y != ty) {
                            pathsOk = false;
                            continue;
                        }
                        for (size_t i = 0; i + 1 < path.size(); ++i) {
                            const int step = std::abs(path[i].x - path[i + 1].x) +
                                             std::abs(path[i].y - path[i + 1].y);
                            if (step != 1) pathsOk = false;
                            if (i > 0 && !game.at(path[i].x, path[i].y).empty()) pathsOk = false;
                        }
                    }
                }
            }
        }
        if (!pathsOk) {
            std::printf("mode %d path validation FAIL\n", level.handle);
            ++failures;
        }

        randomMoves(game, 2500, 0x9e3779b9u + uint32_t(level.handle));

        bool ok = pathsOk && game.score() >= 0 && game.undoLeft() >= 0 && game.timeLeft() >= 0;
        if (game.preview().size() > 256) ok = false;
        for (int y = 0; y < Game::N; ++y) {
            for (int x = 0; x < Game::N; ++x) {
                const Piece& p = game.at(x, y);
                if (p.empty()) continue;
                if (p.kind == PieceKind::Regular && (p.color < 0 || p.color > 8)) ok = false;
                if (p.kind == PieceKind::TwoColor &&
                    (p.color < 0 || p.color > 8 || p.color2 < 0 || p.color2 > 8)) {
                    ok = false;
                }
                if (p.kind == PieceKind::Multiplier && p.mult != 3 && p.mult != 6 && p.mult != 9) {
                    ok = false;
                }
                if (p.kind == PieceKind::Propeller && p.movable()) ok = false;
            }
        }
        int occupied = 0;
        for (int y = 0; y < Game::N; ++y) {
            for (int x = 0; x < Game::N; ++x) {
                if (!game.at(x, y).empty()) ++occupied;
            }
        }
        std::printf("mode %d %-22s start=%2d new=%d moves=%4d score=%6d undo=%d time=%d occ=%2d over=%d %s\n",
                    level.handle, level.name.c_str(), level.startBalls, game.nextNewBalls(),
                    game.moves(), game.score(), game.undoLeft(), game.timeLeft(), occupied,
                    game.gameOver() ? 1 : 0, ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }

    // Verify runtime hot-swapping between original sprite assets and procedural pipeline.
    if (renderer_) {
        const bool origProc = settings_.proceduralGraphics;
        setGraphicsPipeline(true);
        const bool procOk = assets_.isProcedural() &&
                            assets_.ballAtlas() != nullptr &&
                            assets_.fontAtlas() != nullptr &&
                            assets_.titleTexture() != nullptr &&
                            assets_.glowTexture().tex != nullptr &&
                            assets_.glitzernTexture() != nullptr &&
                            assets_.particleTexture().tex != nullptr &&
                            assets_.cloudTexture().tex != nullptr &&
                            assets_.gameOverArt() != nullptr &&
                            boardRenderer_.sprites().empty.valid &&
                            boardRenderer_.sprites().joker.valid &&
                            boardRenderer_.sprites().propeller[0].valid;
        if (!procOk) {
            std::printf("procedural hot-swap FAIL\n");
            ++failures;
        }
        setGraphicsPipeline(origProc);
        const bool restoreOk = (assets_.isProcedural() == origProc) &&
                               (assets_.ballAtlas() != nullptr);
        if (!restoreOk) {
            std::printf("pipeline restore hot-swap FAIL\n");
            ++failures;
        }
    }

    if (failures == 0) std::printf("self-test OK\n");
    return failures == 0 ? 0 : 1;
}

int App::screenshot(const std::string& path, int mode, uint32_t seed, int moves,
                    const std::string& screen) {
    persistOnExit_ = false;
    game_.setSeed(seed ? seed : 1);
    uiMouseX_ = -1000.0f;
    uiMouseY_ = -1000.0f;
    hasBoardHover_ = false;
    boardHoverX_ = -1;
    boardHoverY_ = -1;
    selectedX_ = -1;
    selectedY_ = -1;

    const int modeIdx = levelIndexForHandle(std::clamp(mode, 0, 7));

    if (screen == "statistics" || screen == "statistics-rows" || screen == "statistics-combos") {
        startGame(modeIdx);
        if (moves > 0) {
            randomMoves(game_, moves, seed ? seed : 12345);
            handleGameEvents();
        } else {
            // Seed deterministic 5-ball + 6-ball x2 combo streak so Row Lengths ("5 Balls"/"6 Balls")
            // and Combos ("2 x") chart screenshots render actual bars cleanly.
            game_.debugClearBoard();
            Piece red; red.kind = PieceKind::Regular; red.color = 2;
            Piece blue; blue.kind = PieceKind::Regular; blue.color = 1;
            Piece green; green.kind = PieceKind::Regular; green.color = 5;
            for (int x = 0; x < 4; ++x) game_.debugSet(x, 0, red);
            game_.debugSet(4, 1, red);
            for (int x = 0; x < 5; ++x) game_.debugSet(x, 3, blue);
            game_.debugSet(5, 4, blue);
            game_.debugSet(7, 8, green);
            game_.move(4, 1, 4, 0);
            for (int s = 0; s < 30 && game_.isBusy(); ++s) game_.updateAnimations(0.1f);
            game_.move(5, 4, 5, 3);
            for (int s = 0; s < 30 && game_.isBusy(); ++s) game_.updateAnimations(0.1f);
            game_.move(7, 8, 8, 8);
            for (int s = 0; s < 30 && game_.isBusy(); ++s) game_.updateAnimations(0.1f);
            game_.takeEvents();
            dialogs_.setStatsAllTime(false);
        }
        game_.updateAnimations(2.0f);
        if (screen == "statistics-rows") dialogs_.setStatsTab(1);
        else if (screen == "statistics-combos") dialogs_.setStatsTab(2);
        else dialogs_.setStatsTab(0);
        setScreen(Screen::Statistics);
    } else if (screen == "highscores") {
        startGame(modeIdx);
        game_.updateAnimations(2.0f);
        highscoreMode_ = std::clamp(mode, 0, 7);
        if (highscores_[highscoreMode_].empty()) {
            Persistence::insertHighscore(highscores_, highscoreMode_, "Alice", 480, Persistence::currentDate());
            Persistence::insertHighscore(highscores_, highscoreMode_, "Bob", 265, Persistence::currentDate());
            Persistence::insertHighscore(highscores_, highscoreMode_, "Player", 125, Persistence::currentDate());
        }
        highscoreNotice_.clear();
        setScreen(Screen::Highscores);
    } else if (screen == "gameover") {
        startGame(modeIdx);
        game_.debugClearBoard();
        Piece red;
        red.kind = PieceKind::Regular;
        red.color = 2;
        for (int x = 2; x <= 6; ++x) game_.debugSet(x, 4, red);
        game_.debugResolve();
        game_.updateAnimations(2.0f);
        gameOverHandled_ = true;
        setScreen(Screen::GameOver);
    } else if (screen == "custom") {
        startGame(modeIdx);
        game_.updateAnimations(2.0f);
        dialogs_.beginCustomMode(settings_.custom);
        setScreen(Screen::CustomMode);
    } else if (screen == "tutorial" || screen == "help") {
        startGame(modeIdx);
        game_.updateAnimations(2.0f);
        dialogs_.setTutorialPage(0);
        setScreen(Screen::Tutorial);
    } else if (screen == "strategy" || screen == "strategy-hints") {
        startGame(modeIdx);
        game_.updateAnimations(2.0f);
        setScreen(Screen::StrategyHints);
    } else if (screen == "rules" || screen == "detailed-rules") {
        startGame(modeIdx);
        game_.updateAnimations(2.0f);
        setScreen(Screen::DetailedRules);
    } else if (screen == "about") {
        startGame(modeIdx);
        game_.updateAnimations(2.0f);
        setScreen(Screen::About);
    } else if (screen.rfind("hint", 0) == 0) {
        startGame(modeIdx);
        game_.updateAnimations(2.0f);
        HintId hid = HintId::Joker;
        if (screen == "hint-combo") hid = HintId::Combo;
        else if (screen == "hint-drag" || screen == "hint-questionsign") hid = HintId::DragMove;
        else if (screen == "hint-invalid" || screen == "hint-nopath") hid = HintId::InvalidMove;
        else if (screen == "hint-twocolor") hid = HintId::TwoColor;
        else if (screen == "hint-joker") hid = HintId::Joker;
        else if (screen == "hint-bucket") hid = HintId::PaintBucket;
        else if (screen == "hint-dynamite") hid = HintId::Dynamite;
        else if (screen == "hint-multi") hid = HintId::Multiplier;
        else if (screen == "hint-fan") hid = HintId::Propeller;
        else if (screen == "hint-hourglass") hid = HintId::Hourglass;
        else if (screen == "hint-magnet") hid = HintId::Magnet;
        hints_.openExplicit(hid);
        dialogs_.setHintDontShowAgain(false);
        setScreen(Screen::Hint);
    } else if (screen == "magnet") {
        startGame(modeIdx);
        game_.debugClearBoard();
        Piece mag; mag.kind = PieceKind::Magnet;
        Piece red; red.kind = PieceKind::Regular; red.color = 2;
        Piece blue; blue.kind = PieceKind::Regular; blue.color = 1;
        game_.debugSet(4, 4, mag);
        game_.debugSet(4, 1, red);
        game_.debugSet(1, 4, blue);
        game_.debugSet(7, 4, red);
        selectedX_ = 4; selectedY_ = 4;
        setScreen(Screen::Game);
    } else if (screen == "nameentry") {
        startGame(modeIdx);
        game_.updateAnimations(2.0f);
        pendingScore_ = 125;
        pendingMode_ = std::clamp(mode, 0, 7);
        dialogs_.beginNameEntry("Player");
        setScreen(Screen::NameEntry);
    } else if (screen == "personal") {
        startGame(modeIdx);
        game_.updateAnimations(2.0f);
        settings_.personalLetterShown = true;
        setScreen(Screen::PersonalLetter);
    } else if (screen == "confirm") {
        startGame(modeIdx);
        game_.updateAnimations(2.0f);
        dialogs_.openConfirm(
            ConfirmKind::ModeSwitch,
            "Change Game Mode",
            "The current game will be restarted in Kids mode. Do you want to continue?");
        setScreen(Screen::Confirm);
    } else if (screen == "score") {
        // Real x2 combo clear to capture "3x2" move popup, glitzern2 sparkle, and HUD x2 badge.
        startGame(modeIdx);
        game_.debugClearBoard();
        Piece red;
        red.kind = PieceKind::Regular;
        red.color = 2;
        Piece blue;
        blue.kind = PieceKind::Regular;
        blue.color = 1;
        for (int x = 0; x < 4; ++x) game_.debugSet(x, 1, red);
        game_.debugSet(4, 2, red);
        game_.debugSet(2, 4, red);
        game_.debugSet(3, 4, red);
        game_.debugSet(5, 4, red);
        game_.debugSet(6, 4, red);
        game_.debugSet(4, 5, red);
        game_.debugSet(8, 8, blue);
        game_.takeEvents();

        game_.move(4, 2, 4, 1);
        game_.updateAnimations(game_.moveAnim().duration + 0.01f);
        game_.updateAnimations(2.10f);
        game_.takeEvents();

        game_.move(4, 5, 4, 4);
        game_.updateAnimations(game_.moveAnim().duration + 0.01f);
        handleGameEvents();
        hints_.update(2.0f);
        game_.updateAnimations(0.65f);
        comboDisplay_ = game_.combo();
        comboIn_ = 1.0f;
        comboOut_ = 0.0f;
        setScreen(Screen::Game);
    } else {
        startGame(modeIdx);
        setScreen(Screen::Game);
        if (moves > 0) {
            randomMoves(game_, moves, seed ? seed : 12345);
            handleGameEvents();
        }
        if (!moveDemo_) {
            game_.updateAnimations(2.0f);
            hints_.update(2.0f);
        }
        if (game_.gameOver()) {
            gameOverHandled_ = true;
            setScreen(Screen::GameOver);
        }
        if (pathDemo_) setupPathDemo();
        if (moveDemo_) {
            if (selectedX_ < 0) setupPathDemo();
            if (hasBoardHover_ && selectedX_ >= 0) {
                game_.move(selectedX_, selectedY_, boardHoverX_, boardHoverY_);
                game_.updateAnimations(game_.moveAnim().duration * 0.5f);
                selectedX_ = selectedY_ = -1;
                hasBoardHover_ = false;
                boardHoverX_ = boardHoverY_ = -1;
                uiMouseX_ = uiMouseY_ = -1000.0f;
            }
        }
    }

    ui_.setTextScale(uiScale());
    if (pendingMenuAction_ != 0) {
        activateMenu(pendingMenuAction_);
        pendingMenuAction_ = 0;
    }
    if (!pendingMenuPath_.empty()) {
        if (Platform::isTouchUi()) {
            touchMenu_.open();
        } else {
            menuBar_.setMenuPath(pendingMenuPath_);
        }
    }

    renderFrame();
    SDL_Surface* surf = SDL_RenderReadPixels(renderer_, nullptr);
    SDL_SetRenderTarget(renderer_, nullptr);
    if (!surf) {
        std::fprintf(stderr, "SDL_RenderReadPixels failed: %s\n", SDL_GetError());
        return 1;
    }
    if (!SDL_SaveBMP(surf, path.c_str())) {
        std::fprintf(stderr, "SDL_SaveBMP failed: %s\n", SDL_GetError());
        SDL_DestroySurface(surf);
        return 1;
    }
    SDL_DestroySurface(surf);
    std::printf("Wrote %s\n", path.c_str());
    return 0;
}
