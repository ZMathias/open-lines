#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "assets.h"
#include "audio.h"
#include "game.h"
#include "level.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr int LW = 578;
constexpr int LH = 404;

enum class Screen {
    Menu,
    ModeSelect,
    Playing,
    Paused,
    GameOver,
    Settings,
    Highscores,
    Help
};

struct UIButton {
    SDL_FRect rect{};
    std::string label;
    int id = 0;
    int size = 14;
};

struct UISlider {
    SDL_FRect rect{};
    int id = 0;
    float* value = nullptr;
};

bool pointInRect(float x, float y, const SDL_FRect& r) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

bool fileExists(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return f.good();
}

std::string exeBase() {
    const char* b = SDL_GetBasePath();
    return b ? std::string(b) : std::string();
}

struct ViewTransform {
    float scale = 1.0f;
    float ox = 0.0f;
    float oy = 0.0f;
};

// Integer nearest-neighbour scaling whenever the output is at least as large
// as the native frame; a proportional fit is only used for undersized windows
// so the game is letterboxed instead of cropped.
ViewTransform computeViewTransform(int outW, int outH, int w, int h) {
    ViewTransform t;
    if (outW <= 0 || outH <= 0 || w <= 0 || h <= 0) return t;
    if (outW >= w && outH >= h) {
        t.scale = float(std::max(1, std::min(outW / w, outH / h)));
    } else {
        t.scale = std::min(float(outW) / float(w), float(outH) / float(h));
        if (t.scale <= 0.0f) t.scale = 1.0f;
    }
    t.ox = (float(outW) - float(w) * t.scale) * 0.5f;
    t.oy = (float(outH) - float(h) * t.scale) * 0.5f;
    return t;
}

} // namespace

class App {
public:
    bool init(const std::string& cliData, bool fullscreen, bool mute);
    void shutdown();
    int run();
    int screenshot(const std::string& path, int mode, uint32_t seed, int moves, const std::string& screen);
    int selfTest();
    int rulesTest();
    void setPathDemo(bool v) { pathDemo_ = v; }
    void setMoveDemo(bool v) { moveDemo_ = v; }

private:
    bool loadFonts();
    void loadSettings();
    void saveSettings();
    void loadHighscores();
    void saveHighscores();
    void applySettings();
    void startGame(int index);
    void handleGameEvents();
    void update(float dt);
    void render();
    void renderFrame(int w, int h);
    void presentFrame(int w, int h);
    void ensureFrame(int w, int h);
    int logicalWidth() const;
    int logicalHeight() const;
    void toLogical(float wx, float wy, float& lx, float& ly) const;
    void buildUI();
    void drawBackground();
    void drawPanel(float x, float y, float w, float h);
    void drawMenu();
    void drawModeSelect();
    void drawGame();
    void drawPaused();
    void drawGameOver();
    void drawSettings();
    void drawHighscores();
    void drawHelp();
    void drawButtons();
    void drawButton(const UIButton& b);
    void drawSliders();
    void drawPiece(const Piece& p, float x, float y, float scale);
    void drawMovePath(const std::vector<Cell>& path);
    void drawCellHighlight(int x, int y, SDL_Color color, bool fill);
    void drawBoardPiece(int x, int y, const Piece& p);
    void drawHud();
    void drawText(const std::string& text, float x, float y, int size, SDL_Color color, int align = 0);
    void drawTextShadow(const std::string& text, float x, float y, int size, SDL_Color color, int align = 0);
    void drawBitmapText(const std::string& text, float x, float y, float scale, SDL_Color color);
    float bitmapWidth(const std::string& text, float scale);
    float textWidth(const std::string& text, int size);
    SDL_Texture* textTexture(const std::string& text, int size, SDL_Color color);
    std::string pieceName(const Piece& p) const;
    bool cellAt(float mx, float my, int& cx, int& cy) const;
    void handleClick(float mx, float my);
    void handleBoardClick(float mx, float my);
    void handleSlider(float mx, float my);
    void onButton(int id);
    void addHighscore(int mode, int score);
    int bestScore(int mode) const;
    void randomMoves(Game& game, int count, uint32_t seed);
    bool setupPathDemo();
    void addButton(float x, float y, float w, float h, const std::string& label, int id, int size = 14);
    void addSlider(float x, float y, float w, float h, int id, float* value);
    std::string findDataDir(const std::string& cliData) const;
    std::string findFont() const;

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* frame_ = nullptr;
    int frameW_ = 0;
    int frameH_ = 0;
    int viewW_ = LW;
    int viewH_ = LH;
    Assets assets_;
    Audio audio_;
    std::vector<LevelData> levels_;
    Game game_;

    std::map<int, TTF_Font*> fonts_;
    std::map<std::string, SDL_Texture*> textCache_;
    std::vector<UIButton> buttons_;
    std::vector<UISlider> sliders_;
    int activeSlider_ = 0;

    Screen screen_ = Screen::Menu;
    Screen returnScreen_ = Screen::Menu;
    Screen settingsReturn_ = Screen::Menu;
    int selectedLevel_ = 2;
    int selectedX_ = -1;
    int selectedY_ = -1;
    int dragSourceX_ = -1;
    int dragSourceY_ = -1;
    bool dragCandidate_ = false;
    bool gameOverHandled_ = false;
    bool running_ = true;

    float mouseX_ = 0;
    float mouseY_ = 0;
    bool mouseDown_ = false;
    float animTime_ = 0;
    uint32_t nextSeed_ = 1;

    std::string dataDir_;
    std::string fontPath_;
    std::string prefPath_;
    std::string statusMessage_;

    float musicVolume_ = 0.55f;
    float sfxVolume_ = 0.85f;
    bool musicOn_ = true;
    bool sfxOn_ = true;
    bool fullscreen_ = false;
    bool colorblind_ = false;
    bool reducedMotion_ = false;
    bool pathDemo_ = false;
    bool moveDemo_ = false;

    std::map<int, std::vector<int>> highscores_;
};

bool App::init(const std::string& cliData, bool fullscreen, bool mute) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }
    if (!TTF_Init()) {
        std::fprintf(stderr, "TTF_Init failed: %s\n", SDL_GetError());
        return false;
    }

    // Start large enough for the set3 skin. The window is resized to the
    // selected skin after the assets have been inspected.
    window_ = SDL_CreateWindow("Arcade Lines — Open Source Port", 1273, 890,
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

    dataDir_ = findDataDir(cliData);
    levels_ = loadLevels(dataDir_);

    // Work out the usable display area first so the skin loader can pick set3,
    // set2, or set1 before any native-size textures are built.
    int maxSkinW = 0;
    int maxSkinH = 0;
    SDL_Rect displayBounds{0, 0, 0, 0};
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &displayBounds) &&
        displayBounds.w > 0 && displayBounds.h > 0) {
        maxSkinW = std::max(320, displayBounds.w - 64);
        maxSkinH = std::max(240, displayBounds.h - 64);
    }

    std::string assetError;
    assets_.load(renderer_, dataDir_, &assetError, maxSkinW, maxSkinH);
    statusMessage_ = assetError;
    if (dataDir_.empty()) {
        statusMessage_ = "Original Arcade Lines data not found. Using placeholder art and built-in mode parameters.";
    }

    // Use the largest integer scale of the native skin that fits the display.
    // This keeps every pixel square and avoids the blurry letterbox path.
    {
        const int skinW = assets_.layout().backgroundW;
        const int skinH = assets_.layout().backgroundH;
        const int usableW = maxSkinW > 0 ? maxSkinW : skinW;
        const int usableH = maxSkinH > 0 ? maxSkinH : skinH;
        int scale = std::max(1, std::min(usableW / skinW, usableH / skinH));
        scale = std::min(scale, 2);
        const int winW = skinW * scale;
        const int winH = skinH * scale;
        SDL_SetWindowSize(window_, winW, winH);
        SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        SDL_SetWindowMinimumSize(window_, std::max(skinW, LW), std::max(skinH, LH));
    }

    audio_.init(assets_);
    if (mute) {
        musicOn_ = false;
        sfxOn_ = false;
    }

    fontPath_ = findFont();
    if (!loadFonts()) {
        std::fprintf(stderr, "Could not load UI font. Expected assets/fonts/NotoSans-Regular.ttf\n");
        return false;
    }

    const char* pref = SDL_GetPrefPath("arcade-lines-port", "arcade-lines");
    if (pref) {
        prefPath_ = pref;
        SDL_free(const_cast<char*>(pref));
    }
    loadSettings();
    loadHighscores();

    if (fullscreen) {
        fullscreen_ = true;
        SDL_SetWindowFullscreen(window_, true);
    }
    applySettings();

    if (!levels_.empty()) {
        game_.setSeed(uint32_t(SDL_GetTicks()));
        game_.start(levels_[selectedLevel_]);
    }
    return true;
}

void App::shutdown() {
    saveSettings();
    saveHighscores();
    audio_.shutdown();
    for (auto& [k, tex] : textCache_) SDL_DestroyTexture(tex);
    textCache_.clear();
    for (auto& [k, font] : fonts_) TTF_CloseFont(font);
    fonts_.clear();
    if (frame_) SDL_DestroyTexture(frame_);
    frame_ = nullptr;
    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_) SDL_DestroyWindow(window_);
    TTF_Quit();
    SDL_Quit();
}

bool App::loadFonts() {
    if (fontPath_.empty()) return false;
    for (int size : {10, 12, 14, 16, 20, 24, 28, 40}) {
        TTF_Font* f = TTF_OpenFont(fontPath_.c_str(), float(size));
        if (!f) return false;
        fonts_[size] = f;
    }
    return true;
}

std::string App::findDataDir(const std::string& cliData) const {
    auto valid = [](const std::string& p) {
        if (p.empty()) return false;
        for (int set = 1; set <= 3; ++set) {
            if (fileExists(p + "/resources/Blue Star_Set" + std::to_string(set) + ".als"))
                return true;
        }
        return false;
    };
    if (valid(cliData)) return cliData;

    if (const char* env = std::getenv("ARCADELINES_DATA")) {
        if (valid(env)) return env;
    }

    const std::string base = exeBase();
    std::vector<std::string> candidates = {
        "assets/original",
        "assets",
        base + "assets/original",
        base + "assets",
        base + "../assets/original",
        "/home/archvm/user/game_install/extracted/app"
    };
    for (const auto& c : candidates) {
        if (valid(c)) return c;
    }
    return {};
}

std::string App::findFont() const {
    const std::string base = exeBase();
    std::vector<std::string> candidates = {
        base + "assets/fonts/NotoSans-Regular.ttf",
        "assets/fonts/NotoSans-Regular.ttf",
        base + "../assets/fonts/NotoSans-Regular.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
    };
    for (const auto& c : candidates) if (fileExists(c)) return c;
    return {};
}

void App::loadSettings() {
    if (prefPath_.empty()) return;
    const std::string path = prefPath_ + "settings.txt";
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr(0, eq);
        const std::string v = line.substr(eq + 1);
        try {
            if (k == "music_volume") musicVolume_ = std::stof(v);
            else if (k == "sfx_volume") sfxVolume_ = std::stof(v);
            else if (k == "music_on") musicOn_ = std::stoi(v) != 0;
            else if (k == "sfx_on") sfxOn_ = std::stoi(v) != 0;
            else if (k == "fullscreen") fullscreen_ = std::stoi(v) != 0;
            else if (k == "colorblind") colorblind_ = std::stoi(v) != 0;
            else if (k == "reduced_motion") reducedMotion_ = std::stoi(v) != 0;
        } catch (...) {}
    }
}

void App::saveSettings() {
    if (prefPath_.empty()) return;
    std::ofstream f(prefPath_ + "settings.txt");
    if (!f) return;
    f << "music_volume=" << musicVolume_ << "\n";
    f << "sfx_volume=" << sfxVolume_ << "\n";
    f << "music_on=" << (musicOn_ ? 1 : 0) << "\n";
    f << "sfx_on=" << (sfxOn_ ? 1 : 0) << "\n";
    f << "fullscreen=" << (fullscreen_ ? 1 : 0) << "\n";
    f << "colorblind=" << (colorblind_ ? 1 : 0) << "\n";
    f << "reduced_motion=" << (reducedMotion_ ? 1 : 0) << "\n";
}

void App::applySettings() {
    audio_.setMusicVolume(musicOn_ ? musicVolume_ : 0.0f);
    audio_.setSfxVolume(sfxOn_ ? sfxVolume_ : 0.0f);
    SDL_SetWindowFullscreen(window_, fullscreen_);
}

void App::loadHighscores() {
    highscores_.clear();
    if (prefPath_.empty()) return;
    std::ifstream f(prefPath_ + "highscores.txt");
    int mode = 0, score = 0;
    while (f >> mode >> score) highscores_[mode].push_back(score);
    for (auto& [m, v] : highscores_) {
        std::sort(v.begin(), v.end(), std::greater<int>());
        if (v.size() > 10) v.resize(10);
    }
}

void App::saveHighscores() {
    if (prefPath_.empty()) return;
    std::ofstream f(prefPath_ + "highscores.txt");
    for (const auto& [mode, v] : highscores_)
        for (int s : v) f << mode << ' ' << s << '\n';
}

void App::addHighscore(int mode, int score) {
    if (score <= 0) return;
    auto& v = highscores_[mode];
    v.push_back(score);
    std::sort(v.begin(), v.end(), std::greater<int>());
    if (v.size() > 10) v.resize(10);
    saveHighscores();
}

int App::bestScore(int mode) const {
    auto it = highscores_.find(mode);
    return it == highscores_.end() || it->second.empty() ? 0 : it->second.front();
}

void App::startGame(int index) {
    if (levels_.empty()) return;
    selectedLevel_ = std::clamp(index, 0, int(levels_.size()) - 1);
    game_.setSeed(nextSeed_);
    nextSeed_ = nextSeed_ * 1664525u + 1013904223u;
    game_.start(levels_[selectedLevel_]);
    selectedX_ = selectedY_ = -1;
    gameOverHandled_ = false;
    screen_ = Screen::Playing;
    const std::string title = "Arcade Lines — " + levels_[selectedLevel_].name;
    SDL_SetWindowTitle(window_, title.c_str());
}

void App::handleGameEvents() {
    for (Game::Event e : game_.takeEvents()) {
        switch (e) {
        case Game::Event::Move: audio_.play("plop", 0.55f); break;
        case Game::Event::Clear: audio_.play("plop_away", 0.65f); break;
        case Game::Event::Explosion: audio_.play("explode", 0.75f); break;
        case Game::Event::Combo: audio_.play("combo", 0.65f); break;
        case Game::Event::Fan: audio_.play("fan", 0.75f); break;
        case Game::Event::Hourglass: audio_.play("hourglass", 0.75f); break;
        case Game::Event::Bucket: audio_.play("splash", 0.75f); break;
        case Game::Event::Invalid: audio_.play("error", 0.45f); break;
        case Game::Event::GameOver:
            audio_.play("timeout", 0.75f);
            if (!gameOverHandled_) {
                gameOverHandled_ = true;
                addHighscore(game_.level().handle, game_.score());
                screen_ = Screen::GameOver;
            }
            break;
        }
    }
}

void App::update(float dt) {
    animTime_ += dt;
    if (screen_ == Screen::Playing && !game_.gameOver()) {
        game_.tick(dt);
        handleGameEvents();
    }
}

void App::addButton(float x, float y, float w, float h, const std::string& label, int id, int size) {
    UIButton b;
    b.rect = SDL_FRect{x, y, w, h};
    b.label = label;
    b.id = id;
    b.size = size;
    buttons_.push_back(std::move(b));
}

void App::addSlider(float x, float y, float w, float h, int id, float* value) {
    UISlider s;
    s.rect = SDL_FRect{x, y, w, h};
    s.id = id;
    s.value = value;
    sliders_.push_back(s);
}

void App::buildUI() {
    buttons_.clear();
    sliders_.clear();

    switch (screen_) {
    case Screen::Menu: {
        const float x = (LW - 220) / 2;
        addButton(x, 150, 220, 36, "Play", 100, 20);
        addButton(x, 196, 220, 36, "Settings", 101, 20);
        addButton(x, 242, 220, 36, "Highscores", 102, 20);
        addButton(x, 288, 220, 36, "Help", 103, 20);
        addButton(x, 334, 220, 36, "Quit", 104, 20);
        break;
    }
    case Screen::ModeSelect: {
        for (int i = 0; i < int(levels_.size()) && i < 8; ++i) {
            const int col = i % 2;
            const int row = i / 2;
            addButton(50 + col * 250, 74 + row * 56, 228, 44,
                      levels_[i].name, 200 + i, 16);
        }
        addButton((LW - 120) / 2, 358, 120, 30, "Back", 299, 14);
        break;
    }
    case Screen::Playing: {
        // With the original skin the layout sheet supplies the HUD captions
        // and sound/music buttons. Do not paint modern buttons on top of it;
        // keyboard shortcuts remain available.
        if (!assets_.hasOriginalArt()) {
            addButton(10, 264, 132, 26, "Undo", 300, 14);
            addButton(10, 296, 132, 26, "Pause", 301, 14);
            addButton(10, 328, 132, 26, "Menu", 302, 14);
            addButton(10, 360, 62, 26, sfxOn_ ? "SFX On" : "SFX Off", 303, 12);
            addButton(78, 360, 64, 26, musicOn_ ? "Music On" : "Music Off", 304, 12);
        }
        break;
    }
    case Screen::Paused: {
        const int vw = logicalWidth();
        const float u = float(vw) / float(LW);
        const float bw = 200 * u;
        addButton((vw - bw) / 2, 150 * u, bw, 36 * u, "Resume", 400, int(18 * u));
        addButton((vw - bw) / 2, 196 * u, bw, 36 * u, "Settings", 401, int(18 * u));
        addButton((vw - bw) / 2, 242 * u, bw, 36 * u, "Main Menu", 402, int(18 * u));
        break;
    }
    case Screen::GameOver: {
        const int vw = logicalWidth();
        const float u = float(vw) / float(LW);
        const float bw = 200 * u;
        addButton((vw - bw) / 2, 236 * u, bw, 36 * u, "New Game", 500, int(18 * u));
        addButton((vw - bw) / 2, 282 * u, bw, 36 * u, "Highscores", 502, int(18 * u));
        addButton((vw - bw) / 2, 328 * u, bw, 36 * u, "Main Menu", 501, int(18 * u));
        break;
    }
    case Screen::Settings: {
        addSlider(180, 150, 220, 14, 601, &musicVolume_);
        addSlider(180, 194, 220, 14, 602, &sfxVolume_);
        addButton(189, 232, 200, 30, fullscreen_ ? "Fullscreen: On" : "Fullscreen: Off", 603, 14);
        addButton(189, 270, 200, 30, colorblind_ ? "Colorblind: On" : "Colorblind: Off", 604, 14);
        addButton(189, 308, 200, 30, reducedMotion_ ? "Reduced Motion: On" : "Reduced Motion: Off", 605, 14);
        addButton((LW - 120) / 2, 358, 120, 30, "Back", 600, 14);
        break;
    }
    case Screen::Highscores:
    case Screen::Help:
        addButton((LW - 120) / 2, 358, 120, 30, "Back", 700, 14);
        break;
    }
}

void App::onButton(int id) {
    if (id == 100) { screen_ = Screen::ModeSelect; return; }
    if (id == 101) { settingsReturn_ = Screen::Menu; screen_ = Screen::Settings; return; }
    if (id == 102) { returnScreen_ = Screen::Menu; screen_ = Screen::Highscores; return; }
    if (id == 103) { returnScreen_ = Screen::Menu; screen_ = Screen::Help; return; }
    if (id == 104) { running_ = false; return; }

    if (id >= 200 && id < 208) { startGame(id - 200); return; }
    if (id == 299) { screen_ = Screen::Menu; return; }

    if (id == 300) {
        if (game_.undo()) audio_.play("plop_away", 0.55f);
        else audio_.play("error", 0.4f);
        return;
    }
    if (id == 301) { screen_ = Screen::Paused; return; }
    if (id == 302) { screen_ = Screen::Menu; return; }
    if (id == 303) { sfxOn_ = !sfxOn_; applySettings(); saveSettings(); return; }
    if (id == 304) { musicOn_ = !musicOn_; applySettings(); saveSettings(); return; }

    if (id == 400) { screen_ = Screen::Playing; return; }
    if (id == 401) { settingsReturn_ = Screen::Paused; screen_ = Screen::Settings; return; }
    if (id == 402) { screen_ = Screen::Menu; return; }

    if (id == 500) { startGame(selectedLevel_); return; }
    if (id == 501) { screen_ = Screen::Menu; return; }
    if (id == 502) { returnScreen_ = Screen::GameOver; screen_ = Screen::Highscores; return; }

    if (id == 600) { screen_ = settingsReturn_; return; }
    if (id == 603) { fullscreen_ = !fullscreen_; applySettings(); saveSettings(); return; }
    if (id == 604) { colorblind_ = !colorblind_; saveSettings(); return; }
    if (id == 605) { reducedMotion_ = !reducedMotion_; saveSettings(); return; }

    if (id == 700) { screen_ = returnScreen_; return; }
}

bool App::cellAt(float mx, float my, int& cx, int& cy) const {
    const AlsLayout& L = assets_.layout();
    if (mx < L.boardX || my < L.boardY) return false;
    const int x = int((mx - L.boardX) / L.cell);
    const int y = int((my - L.boardY) / L.cell);
    if (x < 0 || y < 0 || x >= Game::N || y >= Game::N) return false;
    cx = x;
    cy = y;
    return true;
}

void App::handleBoardClick(float mx, float my) {
    if (screen_ != Screen::Playing || game_.gameOver() || game_.moveAnim().active) return;
    int cx = 0, cy = 0;
    if (!cellAt(mx, my, cx, cy)) {
        selectedX_ = selectedY_ = -1;
        return;
    }

    if (selectedX_ >= 0 && selectedY_ >= 0) {
        if (selectedX_ == cx && selectedY_ == cy) {
            selectedX_ = selectedY_ = -1;
            return;
        }
        if (game_.canMove(selectedX_, selectedY_, cx, cy)) {
            const bool ok = game_.move(selectedX_, selectedY_, cx, cy);
            selectedX_ = selectedY_ = -1;
            if (ok) handleGameEvents();
            return;
        }
    }

    const Piece& p = game_.at(cx, cy);
    if (p.movable()) {
        selectedX_ = cx;
        selectedY_ = cy;
        audio_.play("plop", 0.35f);
    } else {
        audio_.play("error", 0.3f);
    }
}

void App::handleSlider(float mx, float my) {
    for (const UISlider& s : sliders_) {
        if (pointInRect(mx, my, SDL_FRect{s.rect.x - 6, s.rect.y - 10, s.rect.w + 12, s.rect.h + 20})) {
            activeSlider_ = s.id;
            const float v = std::clamp((mx - s.rect.x) / s.rect.w, 0.0f, 1.0f);
            if (s.value) *s.value = v;
            applySettings();
            return;
        }
    }
}

void App::handleClick(float mx, float my) {
    for (const UIButton& b : buttons_) {
        if (pointInRect(mx, my, b.rect)) {
            onButton(b.id);
            return;
        }
    }
    if (screen_ == Screen::Settings) {
        handleSlider(mx, my);
        return;
    }
    if (screen_ == Screen::Playing) handleBoardClick(mx, my);
}

void App::drawBackground() {
    SDL_SetRenderDrawColor(renderer_, 12, 16, 24, 255);
    SDL_RenderClear(renderer_);
    if (assets_.background()) {
        SDL_FRect dst{0, 0, float(viewW_), float(viewH_)};
        SDL_RenderTexture(renderer_, assets_.background(), nullptr, &dst);
    } else {
        SDL_FRect r{0, 0, float(viewW_), float(viewH_)};
        SDL_SetRenderDrawColor(renderer_, 24, 30, 44, 255);
        SDL_RenderFillRect(renderer_, &r);
    }
}

void App::drawPanel(float x, float y, float w, float h) {
    SDL_FRect r{x, y, w, h};
    SDL_SetRenderDrawColor(renderer_, 10, 14, 22, 215);
    SDL_RenderFillRect(renderer_, &r);
    SDL_SetRenderDrawColor(renderer_, 70, 110, 160, 220);
    SDL_RenderRect(renderer_, &r);
    SDL_FRect inner{x + 2, y + 2, w - 4, h - 4};
    SDL_SetRenderDrawColor(renderer_, 30, 42, 58, 160);
    SDL_RenderRect(renderer_, &inner);
}

void App::drawText(const std::string& text, float x, float y, int size, SDL_Color color, int align) {
    if (text.empty() || fonts_.empty()) return;
    TTF_Font* font = nullptr;
    auto it = fonts_.lower_bound(size);
    if (it == fonts_.end()) font = fonts_.rbegin()->second;
    else font = it->second;
    if (!font) return;

    SDL_Texture* tex = textTexture(text, size, color);
    if (!tex) return;
    float tw = 0, th = 0;
    SDL_GetTextureSize(tex, &tw, &th);
    float dx = x;
    if (align == 1) dx -= tw * 0.5f;
    else if (align == 2) dx -= tw;
    SDL_FRect dst{dx, y, tw, th};
    SDL_RenderTexture(renderer_, tex, nullptr, &dst);
}

void App::drawTextShadow(const std::string& text, float x, float y, int size, SDL_Color color, int align) {
    drawText(text, x + 1.5f, y + 1.5f, size, SDL_Color{0, 0, 0, 190}, align);
    drawText(text, x, y, size, color, align);
}

float App::textWidth(const std::string& text, int size) {
    if (text.empty() || fonts_.empty()) return 0;
    TTF_Font* font = nullptr;
    auto it = fonts_.lower_bound(size);
    if (it == fonts_.end()) font = fonts_.rbegin()->second;
    else font = it->second;
    if (!font) return 0;
    int w = 0, h = 0;
    TTF_GetStringSize(font, text.c_str(), text.size(), &w, &h);
    return float(w);
}

SDL_Texture* App::textTexture(const std::string& text, int size, SDL_Color color) {
    const std::string key = text + "#" + std::to_string(size) + "#" +
                            std::to_string(color.r) + "," + std::to_string(color.g) + "," +
                            std::to_string(color.b) + "," + std::to_string(color.a);
    auto it = textCache_.find(key);
    if (it != textCache_.end()) return it->second;

    TTF_Font* font = nullptr;
    auto fit = fonts_.lower_bound(size);
    if (fit == fonts_.end()) font = fonts_.rbegin()->second;
    else font = fit->second;
    if (!font) return nullptr;

    SDL_Surface* surf = TTF_RenderText_Blended(font, text.c_str(), text.size(), color);
    if (!surf) return nullptr;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surf);
    SDL_DestroySurface(surf);
    if (tex) {
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
        textCache_[key] = tex;
    }
    return tex;
}

void App::drawBitmapText(const std::string& text, float x, float y, float scale, SDL_Color color) {
    if (!assets_.fontAtlas() || assets_.layout().fontChars.empty()) {
        drawText(text, x, y, int(18 * scale), color);
        return;
    }
    SDL_Texture* tex = assets_.fontAtlas();
    SDL_SetTextureColorMod(tex, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(tex, color.a);
    float cx = x;
    for (char c : text) {
        auto it = assets_.layout().fontChars.find(c);
        if (it == assets_.layout().fontChars.end()) {
            if (c == ' ') cx += 8 * scale;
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

float App::bitmapWidth(const std::string& text, float scale) {
    if (!assets_.fontAtlas() || assets_.layout().fontChars.empty()) {
        return textWidth(text, int(18 * scale));
    }
    float w = 0;
    for (char c : text) {
        auto it = assets_.layout().fontChars.find(c);
        if (it != assets_.layout().fontChars.end()) w += it->second.w * scale;
        else if (c == ' ') w += 8 * scale;
    }
    return w;
}

std::string App::pieceName(const Piece& p) const {
    // Original colour order: 0 black, 1 blue, 2 red, 3 white, 4 yellow,
    // 5 green, 6 orange, 7 lblue, 8 purple.
    static const char* regular[9] = {
        "black", "blue", "red", "white", "yellow",
        "green", "orange", "lblue", "purple"
    };
    switch (p.kind) {
    case PieceKind::Regular:
        return regular[std::clamp(p.color, 0, 8)];
    case PieceKind::TwoColor:
        if (p.color == 1 && p.color2 == 3) return "twocolorbluewhite";
        if (p.color == 2 && p.color2 == 6) return "twocolorredorange";
        if (p.color == 5 && p.color2 == 4) return "twocolorgreenyellow";
        return "twocolorredorange";
    case PieceKind::Joker: return "joker";
    case PieceKind::Dynamite: return "dynamite";
    case PieceKind::Bucket: return "eimer";
    case PieceKind::Multiplier:
        if (p.mult == 3) return "3x";
        if (p.mult == 6) return "6x";
        return "9x";
    case PieceKind::Hourglass: return "hourglass";
    case PieceKind::Magnet: return "magnet";
    case PieceKind::Fan: {
        const int frame = reducedMotion_ ? 0 : int(animTime_ * 8.0f) % 5;
        return "propeller" + std::to_string(frame);
    }
    default: return {};
    }
}

void App::drawPiece(const Piece& p, float x, float y, float scale) {
    if (p.empty()) return;
    const std::string name = pieceName(p);
    if (name.empty()) return;
    Sprite s = assets_.sprite(name);
    if (!s.valid) {
        const float cell = float(assets_.layout().cell);
        SDL_FRect r{x + cell * 0.12f, y + cell * 0.12f, cell * 0.76f, cell * 0.76f};
        SDL_SetRenderDrawColor(renderer_, 200, 200, 200, 220);
        SDL_RenderFillRect(renderer_, &r);
        return;
    }
    const float cell = float(assets_.layout().cell);
    const float w = cell * scale;
    const float ox = x + (cell - w) * 0.5f;
    const float oy = y + (cell - w) * 0.5f;
    SDL_FRect dst{ox, oy, w, w};
    SDL_RenderTexture(renderer_, assets_.textureFor(s), &s.src, &dst);

    if (colorblind_ && (p.kind == PieceKind::Regular || p.kind == PieceKind::TwoColor)) {
        static const char* letters[9] = {"K", "B", "R", "W", "Y", "G", "O", "L", "P"};
        std::string letter = p.kind == PieceKind::TwoColor ? "2" : letters[std::clamp(p.color, 0, 8)];
        drawTextShadow(letter, x + cell * 0.5f, y + cell * 0.22f, 14, SDL_Color{255, 255, 255, 255}, 1);
    }
}

void App::drawMovePath(const std::vector<Cell>& path) {
    if (path.size() < 2) return;
    const AlsLayout& L = assets_.layout();
    const float half = L.cell * 0.5f;
    auto center = [&](const Cell& c) {
        return SDL_FPoint{float(L.boardX + c.x * L.cell) + half,
                          float(L.boardY + c.y * L.cell) + half};
    };
    const float pulse = 0.75f + 0.25f * std::sin(animTime_ * 5.0f);
    const Uint8 baseAlpha = Uint8(205 * pulse);
    const float u = float(L.cell) / 36.0f;

    // The original switches path cells to the light-blue "emptyhigh" frame.
    // Draw that frame first, then a thin route line on top for readability.
    const Sprite high = assets_.sprite("emptyhigh");
    for (size_t i = 1; i < path.size(); ++i) {
        SDL_FRect r{float(L.boardX + path[i].x * L.cell),
                    float(L.boardY + path[i].y * L.cell),
                    float(L.cell), float(L.cell)};
        if (high.valid && assets_.textureFor(high)) {
            SDL_RenderTexture(renderer_, assets_.textureFor(high), &high.src, &r);
        } else {
            SDL_SetRenderDrawColor(renderer_, 120, 205, 255, Uint8(38 * pulse));
            SDL_RenderFillRect(renderer_, &r);
        }
    }

    for (size_t i = 0; i + 1 < path.size(); ++i) {
        const SDL_FPoint a = center(path[i]);
        const SDL_FPoint b = center(path[i + 1]);
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len < 0.001f) continue;
        const float nx = -dy / len;
        const float ny = dx / len;
        const int span = std::max(1, int(std::lround(3.0f * u)));
        for (int off = -span; off <= span; ++off) {
            const Uint8 alpha = off == 0 ? baseAlpha : Uint8(baseAlpha * 0.30f);
            SDL_SetRenderDrawColor(renderer_, 110, 205, 255, alpha);
            SDL_RenderLine(renderer_, a.x + nx * off, a.y + ny * off,
                           b.x + nx * off, b.y + ny * off);
        }
    }

    for (size_t i = 1; i + 1 < path.size(); ++i) {
        const SDL_FPoint p = center(path[i]);
        const float d = 2.5f * u;
        SDL_FRect dot{p.x - d, p.y - d, d * 2, d * 2};
        SDL_SetRenderDrawColor(renderer_, 190, 235, 255, Uint8(225 * pulse));
        SDL_RenderFillRect(renderer_, &dot);
    }

    const SDL_FPoint dst = center(path.back());
    for (int r = 7; r <= 11; r += 4) {
        const float rr = float(r) * u;
        SDL_FRect ring{dst.x - rr, dst.y - rr, rr * 2, rr * 2};
        SDL_SetRenderDrawColor(renderer_, 165, 225, 255, Uint8(190 * pulse));
        SDL_RenderRect(renderer_, &ring);
    }
}

void App::drawCellHighlight(int x, int y, SDL_Color color, bool fill) {
    const AlsLayout& L = assets_.layout();
    const float u = float(L.cell) / 36.0f;
    const float inset = std::max(1.0f, 1.0f * u);
    SDL_FRect r{float(L.boardX + x * L.cell) + inset, float(L.boardY + y * L.cell) + inset,
                float(L.cell) - inset * 2, float(L.cell) - inset * 2};
    if (fill) {
        SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
        SDL_RenderFillRect(renderer_, &r);
    }
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, 255);
    SDL_RenderRect(renderer_, &r);
    SDL_FRect r2{r.x + inset, r.y + inset, r.w - inset * 2, r.h - inset * 2};
    SDL_RenderRect(renderer_, &r2);
}

void App::drawBoardPiece(int x, int y, const Piece& p) {
    const AlsLayout& L = assets_.layout();
    const float px = float(L.boardX + x * L.cell);
    const float py = float(L.boardY + y * L.cell);
    float scale = 1.0f;
    if (!reducedMotion_) {
        for (const SpawnAnim& s : game_.spawnAnims()) {
            if (s.x == x && s.y == y) {
                const float t = std::min(1.0f, s.t / 0.22f);
                scale = 0.55f + 0.45f * t;
                break;
            }
        }
    }
    drawPiece(p, px, py, scale);
}

void App::drawHud() {
    const AlsLayout& L = assets_.layout();
    const float k = float(L.backgroundW) / 1273.0f;

    // The original background already contains the labels and boxes. Only add
    // labels when the placeholder theme is in use.
    if (!assets_.hasOriginalArt()) {
        drawText("SCORE", 10, 120, 10, SDL_Color{220, 230, 245, 200});
        drawText("NEXT", L.previewX - 2, L.previewY - 20, 10, SDL_Color{220, 230, 245, 200});
        if (game_.timeBased()) {
            drawText("TIME", 10, 205, 10, SDL_Color{220, 230, 245, 200});
        }
    } else {
        // The original draws cropped caption sprites from the layout sheet,
        // not text. The sheet is always the full set3 sheet; the set1/set2
        // captions are scaled by the same factor as their background.
        auto drawCaption = [&](const char* name, int x, int y) {
            Sprite s = assets_.sprite(name);
            if (!s.valid || !assets_.sheet()) return;
            SDL_FRect dst{float(x), float(y), s.src.w * k, s.src.h * k};
            SDL_RenderTexture(renderer_, assets_.sheet(), &s.src, &dst);
        };
        // The "2000" caption variants belong to the separate 2000 edition,
        // not to a score threshold. Use the standard captions for 1.81.
        drawCaption("scorecaption0", L.scoreCaptionX, L.scoreCaptionY);
        drawCaption("previewcaption0", L.previewCaptionX, L.previewCaptionY);
        if (game_.timeBased()) {
            drawCaption("timecaption0", L.timeCaptionX, L.timeCaptionY);
        }
        if (L.undoCaptionX || L.undoCaptionY) {
            drawCaption("undocaption0", L.undoCaptionX, L.undoCaptionY);
        }
        drawCaption(sfxOn_ ? "soundbutton_enabled" : "soundbutton_disabled",
                    L.soundButtonX, L.soundButtonY);
        drawCaption(musicOn_ ? "musicbutton_enabled" : "musicbutton_disabled",
                    L.musicButtonX, L.musicButtonY);
    }

    char scoreBuf[32];
    std::snprintf(scoreBuf, sizeof(scoreBuf), "%06d", game_.score());
    const float scoreScale = 1.0f;
    drawBitmapText(scoreBuf, float(L.scoreX) - bitmapWidth(scoreBuf, scoreScale) * 0.5f,
                   float(L.scoreY), scoreScale, SDL_Color{255, 255, 255, 255});

    if (game_.combo() > 1) {
        const std::string combo = "x" + std::to_string(game_.combo());
        drawBitmapText(combo, float(L.scoreX) - bitmapWidth(combo, 1.0f) * 0.5f,
                       float(L.scoreY + 28), 1.0f, SDL_Color{255, 225, 120, 255});
    }

    if (game_.timeBased()) {
        // The time bewell is a separate crop of the layout sheet in the set3
        // script. set1/set2 use the transformed version of the same crop.
        if (assets_.hasOriginalArt() && assets_.sheet()) {
            Sprite bw = assets_.sprite("timebewell");
            if (!bw.valid) {
                bw.src = SDL_FRect{19, 257, 281, 103};
                bw.valid = true;
                bw.sheet = SpriteSheet::Background;
            }
            SDL_FRect dst{float(L.timeBewellX), float(L.timeBewellY),
                          bw.src.w * k, bw.src.h * k};
            SDL_RenderTexture(renderer_, assets_.sheet(), &bw.src, &dst);
        }
        const int t = std::max(0, game_.timeLeft());
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d:%02d", t / 60, t % 60);
        const SDL_Color c = t <= 10 ? SDL_Color{255, 90, 80, 255} : SDL_Color{255, 255, 255, 255};
        drawBitmapText(buf, float(L.timeX) - bitmapWidth(buf, 1.0f) * 0.5f,
                       float(L.timeY), 1.0f, c);
    }

    // Preview column.
    const auto& preview = game_.preview();
    const int shownPreview = std::min({int(preview.size()), L.maxPreview, L.maxPreviewShown});
    for (int i = 0; i < shownPreview; ++i) {
        const float px = float(L.previewX);
        const float py = float(L.previewY + i * (L.cell + L.previewGap));
        drawPiece(preview[i], px, py, 1.0f);
    }
}

void App::drawGame() {
    const AlsLayout& L = assets_.layout();

    // Empty cells / board grid. The original empty-cell sprite is opaque and
    // covers the layout sheet that the background texture contains.
    const Sprite empty = assets_.sprite("empty");
    for (int y = 0; y < Game::N; ++y) {
        for (int x = 0; x < Game::N; ++x) {
            SDL_FRect r{float(L.boardX + x * L.cell), float(L.boardY + y * L.cell),
                        float(L.cell), float(L.cell)};
            if (empty.valid && assets_.textureFor(empty)) {
                SDL_RenderTexture(renderer_, assets_.textureFor(empty), &empty.src, &r);
            } else {
                SDL_SetRenderDrawColor(renderer_, 150, 160, 175, 255);
                SDL_RenderFillRect(renderer_, &r);
                SDL_SetRenderDrawColor(renderer_, 70, 82, 102, 90);
                SDL_RenderRect(renderer_, &r);
            }
        }
    }

    int hx = -1, hy = -1;
    const bool hasHover = cellAt(mouseX_, mouseY_, hx, hy);

    // Light-blue route preview, exactly the kind of path the original shows
    // when hovering while a piece is selected. The path is drawn beneath the
    // pieces so only empty cells show it.
    if (selectedX_ >= 0 && selectedY_ >= 0 && hasHover &&
        !(hx == selectedX_ && hy == selectedY_) && game_.at(hx, hy).empty()) {
        const std::vector<Cell> path = game_.findPath(selectedX_, selectedY_, hx, hy);
        if (path.size() >= 2) drawMovePath(path);
        else drawCellHighlight(hx, hy, SDL_Color{255, 90, 90, 45}, true);
    }

    // Pieces.
    for (int y = 0; y < Game::N; ++y) {
        for (int x = 0; x < Game::N; ++x) {
            const Piece& p = game_.at(x, y);
            if (p.empty()) continue;
            if (game_.moveAnim().active && game_.moveAnim().tx == x && game_.moveAnim().ty == y) continue;
            drawBoardPiece(x, y, p);
        }
    }

    // Moving piece follows the full path, including corners.
    if (game_.moveAnim().active) {
        const auto& m = game_.moveAnim();
        if (m.path.size() >= 2) {
            const float u = std::clamp(m.t / std::max(0.001f, m.duration), 0.0f, 1.0f);
            const float pos = u * float(m.path.size() - 1);
            const int seg = std::min(int(pos), int(m.path.size()) - 2);
            const float f = pos - float(seg);
            const Cell& a = m.path[seg];
            const Cell& b = m.path[seg + 1];
            const float cx = a.x + (b.x - a.x) * f;
            const float cy = a.y + (b.y - a.y) * f;
            const float px = float(L.boardX) + cx * L.cell;
            const float py = float(L.boardY) + cy * L.cell - std::sin(f * 3.14159265f) * (L.cell / 36.0f * 1.2f);
            drawPiece(m.piece, px, py, 1.0f);
        } else {
            float t = std::min(1.0f, m.t / std::max(0.001f, m.duration));
            t = 1.0f - (1.0f - t) * (1.0f - t);
            const float px = float(L.boardX) + (m.fx + (m.tx - m.fx) * t) * L.cell;
            const float py = float(L.boardY) + (m.fy + (m.ty - m.fy) * t) * L.cell;
            drawPiece(m.piece, px, py, 1.0f);
        }
    }

    // Explosions.
    if (!game_.explosions().empty()) {
        SDL_SetTextureBlendMode(assets_.ballAtlas(), SDL_BLENDMODE_ADD);
        for (const Explosion& e : game_.explosions()) {
            const int frame = std::clamp(int(e.t / 0.45f * 14.0f), 0, 13);
            Sprite s = assets_.sprite("explosion" + std::to_string(frame));
            if (!s.valid || !assets_.textureFor(s)) continue;
            SDL_FRect dst{float(L.boardX + e.x * L.cell), float(L.boardY + e.y * L.cell),
                          float(L.cell), float(L.cell)};
            SDL_RenderTexture(renderer_, assets_.textureFor(s), &s.src, &dst);
        }
        SDL_SetTextureBlendMode(assets_.ballAtlas(), SDL_BLENDMODE_BLEND);
    }

    // Selected piece and hover highlight.
    if (selectedX_ >= 0 && selectedY_ >= 0) {
        drawCellHighlight(selectedX_, selectedY_, SDL_Color{255, 230, 120, 45}, true);
    }
    if (hasHover && !(hx == selectedX_ && hy == selectedY_)) {
        drawCellHighlight(hx, hy, SDL_Color{150, 200, 255, 35}, true);
    }

    drawHud();

    // Original title lettering, positioned by the .als layout. The sheet has
    // no title of its own; the title sprite carries its own soft shadow.
    Sprite title = assets_.sprite("title0");
    if (title.valid && assets_.titleTexture()) {
        SDL_FRect dst{float(L.titleX), float(L.titleY), title.src.w, title.src.h};
        SDL_RenderTexture(renderer_, assets_.titleTexture(), &title.src, &dst);
    } else if (!assets_.hasOriginalArt()) {
        drawTextShadow("ARCADE LINES", 10, 10, 24, SDL_Color{235, 245, 255, 255});
    }
}

void App::drawMenu() {
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 220);
    SDL_FRect overlay{0, 0, float(LW), float(LH)};
    SDL_RenderFillRect(renderer_, &overlay);
    drawPanel(140, 26, 300, 364);

    drawTextShadow("ARCADE LINES", LW / 2.0f, 54, 40, SDL_Color{235, 245, 255, 255}, 1);
    drawText("Open Source Port", LW / 2.0f, 108, 16, SDL_Color{150, 200, 240, 255}, 1);
    drawText("A faithful reimplementation of the 2004 classic", LW / 2.0f, 128, 12,
             SDL_Color{190, 205, 225, 230}, 1);

    if (!statusMessage_.empty()) {
        drawText(statusMessage_, LW / 2.0f, 380, 10, SDL_Color{255, 210, 120, 230}, 1);
    }
}

void App::drawModeSelect() {
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 220);
    SDL_FRect overlay{0, 0, float(LW), float(LH)};
    SDL_RenderFillRect(renderer_, &overlay);

    drawTextShadow("SELECT MODE", LW / 2.0f, 30, 28, SDL_Color{235, 245, 255, 255}, 1);

    int hovered = -1;
    for (const UIButton& b : buttons_) {
        if (b.id >= 200 && b.id < 208 && pointInRect(mouseX_, mouseY_, b.rect)) hovered = b.id - 200;
    }
    if (hovered >= 0 && hovered < int(levels_.size())) {
        const LevelData& d = levels_[hovered];
        char buf[256];
        std::snprintf(buf, sizeof(buf), "Colors: %d   Start balls: %d   New per move: %d   Specials: J%d T%d B%d D%d M%d F%d",
                      d.regularColors, d.startBalls, d.startNewBallsPerMove,
                      d.jokerProb, d.twoColorProb, d.bucketProb, d.dynamiteProb,
                      d.multiplicatorProb, d.propellerProb);
        drawText(buf, LW / 2.0f, 330, 10, SDL_Color{200, 220, 240, 230}, 1);
    }
}

void App::drawPaused() {
    const float u = float(viewW_) / float(LW);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 170);
    SDL_FRect overlay{0, 0, float(viewW_), float(viewH_)};
    SDL_RenderFillRect(renderer_, &overlay);
    drawTextShadow("PAUSED", viewW_ / 2.0f, 90 * u, int(34 * u), SDL_Color{235, 245, 255, 255}, 1);
    drawText("Score: " + std::to_string(game_.score()), viewW_ / 2.0f, 124 * u, int(16 * u),
             SDL_Color{255, 225, 120, 255}, 1);
}

void App::drawGameOver() {
    const float u = float(viewW_) / float(LW);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 180);
    SDL_FRect overlay{0, 0, float(viewW_), float(viewH_)};
    SDL_RenderFillRect(renderer_, &overlay);
    drawTextShadow("GAME OVER", viewW_ / 2.0f, 84 * u, int(38 * u), SDL_Color{255, 120, 100, 255}, 1);
    drawText("Score: " + std::to_string(game_.score()), viewW_ / 2.0f, 140 * u, int(22 * u),
             SDL_Color{255, 255, 255, 255}, 1);
    drawText("Best: " + std::to_string(bestScore(game_.level().handle)), viewW_ / 2.0f, 170 * u, int(16 * u),
             SDL_Color{255, 225, 120, 255}, 1);
}

void App::drawSettings() {
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 225);
    SDL_FRect overlay{0, 0, float(LW), float(LH)};
    SDL_RenderFillRect(renderer_, &overlay);
    drawPanel(150, 30, 300, 360);

    drawTextShadow("SETTINGS", LW / 2.0f, 40, 28, SDL_Color{235, 245, 255, 255}, 1);
    drawText("Music volume", 180, 132, 14, SDL_Color{220, 230, 245, 255});
    drawText("SFX volume", 180, 176, 14, SDL_Color{220, 230, 245, 255});
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d%%", int(musicVolume_ * 100));
    drawText(buf, 410, 132, 12, SDL_Color{255, 225, 120, 255});
    std::snprintf(buf, sizeof(buf), "%d%%", int(sfxVolume_ * 100));
    drawText(buf, 410, 176, 12, SDL_Color{255, 225, 120, 255});
}

void App::drawHighscores() {
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 225);
    SDL_FRect overlay{0, 0, float(LW), float(LH)};
    SDL_RenderFillRect(renderer_, &overlay);
    drawPanel(24, 24, 530, 360);

    drawTextShadow("HIGHSCORES", LW / 2.0f, 30, 28, SDL_Color{235, 245, 255, 255}, 1);
    for (int i = 0; i < int(levels_.size()) && i < 8; ++i) {
        const int col = i % 2;
        const int row = i / 2;
        const float x = 40 + col * 270;
        const float y = 78 + row * 66;
        drawText(levels_[i].name, x, y, 14, SDL_Color{150, 210, 255, 255});
        const auto it = highscores_.find(levels_[i].handle);
        if (it == highscores_.end() || it->second.empty()) {
            drawText("—", x + 10, y + 18, 12, SDL_Color{180, 190, 205, 200});
        } else {
            for (int k = 0; k < int(it->second.size()) && k < 3; ++k) {
                drawText(std::to_string(k + 1) + ". " + std::to_string(it->second[k]),
                         x + 10 + k * 80, y + 18, 12, SDL_Color{255, 225, 120, 230});
            }
        }
    }
}

void App::drawHelp() {
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 225);
    SDL_FRect overlay{0, 0, float(LW), float(LH)};
    SDL_RenderFillRect(renderer_, &overlay);
    drawPanel(28, 24, 522, 360);

    drawTextShadow("HOW TO PLAY", LW / 2.0f, 26, 26, SDL_Color{235, 245, 255, 255}, 1);
    const std::vector<std::string> lines = {
        "Move one piece per turn through connected empty cells. It can turn corners.",
        "The light-blue path preview shows the route the selected piece will take.",
        "Align 5 or more same-colored pieces in a row, column, or diagonal to clear them.",
        "Diagonal rows score as if they were one ball longer.",
        "Clearing moves do not spawn new pieces. Consecutive clears build combo multipliers.",
        "Specials: Joker, two-color, fan, dynamite, paint bucket, multipliers, hourglass.",
        "Time mode: longer rows and combos add time. Hourglass adds 15 seconds.",
        "",
        "Controls: click a piece, then a destination.",
        "Ctrl+Z undo   Esc pause   F11 fullscreen   M music",
        "",
        "Original art and audio are loaded from your Arcade Lines installation.",
        "This project is not affiliated with Lobstersoft or Adrian Grigore."
    };
    float y = 66;
    for (const auto& s : lines) {
        drawText(s, 50, y, 12, SDL_Color{215, 225, 240, 240});
        y += 19;
    }
}

void App::drawButton(const UIButton& b) {
    const bool hover = pointInRect(mouseX_, mouseY_, b.rect);
    SDL_FRect r = b.rect;
    SDL_SetRenderDrawColor(renderer_, hover ? 45 : 28, hover ? 78 : 44, hover ? 120 : 66, 225);
    SDL_RenderFillRect(renderer_, &r);
    SDL_SetRenderDrawColor(renderer_, hover ? 140 : 80, hover ? 200 : 120, hover ? 255 : 170, 255);
    SDL_RenderRect(renderer_, &r);
    drawText(b.label, r.x + r.w / 2, r.y + (r.h - b.size) / 2 - 1, b.size,
             SDL_Color{235, 245, 255, 255}, 1);
}

void App::drawButtons() {
    for (const UIButton& b : buttons_) drawButton(b);
}

void App::drawSliders() {
    for (const UISlider& s : sliders_) {
        SDL_SetRenderDrawColor(renderer_, 20, 26, 38, 230);
        SDL_RenderFillRect(renderer_, &s.rect);
        SDL_SetRenderDrawColor(renderer_, 80, 110, 150, 255);
        SDL_RenderRect(renderer_, &s.rect);
        const float v = s.value ? std::clamp(*s.value, 0.0f, 1.0f) : 0.0f;
        SDL_FRect fill{s.rect.x, s.rect.y, s.rect.w * v, s.rect.h};
        SDL_SetRenderDrawColor(renderer_, 90, 180, 240, 255);
        SDL_RenderFillRect(renderer_, &fill);
        SDL_FRect knob{s.rect.x + s.rect.w * v - 4, s.rect.y - 4, 8, s.rect.h + 8};
        SDL_SetRenderDrawColor(renderer_, 235, 245, 255, 255);
        SDL_RenderFillRect(renderer_, &knob);
    }
}

int App::logicalWidth() const {
    if (screen_ == Screen::Playing || screen_ == Screen::Paused || screen_ == Screen::GameOver) {
        return assets_.layout().backgroundW;
    }
    return LW;
}

int App::logicalHeight() const {
    if (screen_ == Screen::Playing || screen_ == Screen::Paused || screen_ == Screen::GameOver) {
        return assets_.layout().backgroundH;
    }
    return LH;
}

void App::ensureFrame(int w, int h) {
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

void App::renderFrame(int w, int h) {
    ensureFrame(w, h);
    viewW_ = w;
    viewH_ = h;
    SDL_SetRenderTarget(renderer_, frame_);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);

    drawBackground();

    switch (screen_) {
    case Screen::Menu: drawMenu(); break;
    case Screen::ModeSelect: drawModeSelect(); break;
    case Screen::Playing: drawGame(); break;
    case Screen::Paused: drawGame(); drawPaused(); break;
    case Screen::GameOver: drawGame(); drawGameOver(); break;
    case Screen::Settings: drawSettings(); break;
    case Screen::Highscores: drawHighscores(); break;
    case Screen::Help: drawHelp(); break;
    }

    drawButtons();
    if (screen_ == Screen::Settings) drawSliders();
}

void App::presentFrame(int w, int h) {
    SDL_SetRenderTarget(renderer_, nullptr);

    int outW = w;
    int outH = h;
    SDL_GetRenderOutputSize(renderer_, &outW, &outH);
    if (outW <= 0 || outH <= 0) {
        outW = w;
        outH = h;
    }

    const ViewTransform t = computeViewTransform(outW, outH, w, h);
    const float dstW = float(w) * t.scale;
    const float dstH = float(h) * t.scale;
    SDL_FRect dst{t.ox, t.oy, dstW, dstH};

    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    SDL_RenderTexture(renderer_, frame_, nullptr, &dst);
}

void App::toLogical(float wx, float wy, float& lx, float& ly) const {
    int outW = 0;
    int outH = 0;
    SDL_GetRenderOutputSize(renderer_, &outW, &outH);
    const int w = logicalWidth();
    const int h = logicalHeight();
    const ViewTransform t = computeViewTransform(outW, outH, w, h);
    lx = (wx - t.ox) / t.scale;
    ly = (wy - t.oy) / t.scale;
}

void App::render() {
    const int w = logicalWidth();
    const int h = logicalHeight();
    renderFrame(w, h);
    presentFrame(w, h);
}

int App::run() {
    Uint64 last = SDL_GetTicks();
    while (running_) {
        buildUI();

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                running_ = false;
            } else if (e.type == SDL_EVENT_KEY_DOWN) {
                const SDL_Keycode key = e.key.key;
                const bool ctrl = (e.key.mod & SDL_KMOD_CTRL) != 0;
                if (key == SDLK_ESCAPE) {
                    if (screen_ == Screen::Playing) screen_ = Screen::Paused;
                    else if (screen_ == Screen::Paused) screen_ = Screen::Playing;
                    else if (screen_ == Screen::Menu) running_ = false;
                    else screen_ = Screen::Menu;
                } else if (key == SDLK_F11) {
                    fullscreen_ = !fullscreen_;
                    applySettings();
                    saveSettings();
                } else if (key == SDLK_M) {
                    musicOn_ = !musicOn_;
                    applySettings();
                    saveSettings();
                } else if (ctrl && key == SDLK_Z) {
                    if (screen_ == Screen::Playing) {
                        if (game_.undo()) audio_.play("plop_away", 0.55f);
                        else audio_.play("error", 0.4f);
                    }
                } else if (key == SDLK_F1) {
                    returnScreen_ = screen_;
                    screen_ = Screen::Help;
                }
            } else if (e.type == SDL_EVENT_MOUSE_MOTION) {
                float lx = 0, ly = 0;
                toLogical(e.motion.x, e.motion.y, lx, ly);
                mouseX_ = lx;
                mouseY_ = ly;
                if (activeSlider_) {
                    for (const UISlider& s : sliders_) {
                        if (s.id == activeSlider_ && s.value) {
                            *s.value = std::clamp((lx - s.rect.x) / s.rect.w, 0.0f, 1.0f);
                            applySettings();
                        }
                    }
                }
            } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                float lx = 0, ly = 0;
                toLogical(e.button.x, e.button.y, lx, ly);
                mouseX_ = lx;
                mouseY_ = ly;
                if (e.button.button == SDL_BUTTON_LEFT) {
                    mouseDown_ = true;
                    handleClick(lx, ly);
                    // The original also supports press-drag-release. The
                    // click above selected the piece; remember it as a drag
                    // candidate until the button comes up.
                    if (screen_ == Screen::Playing && selectedX_ >= 0) {
                        int cx = 0, cy = 0;
                        if (cellAt(lx, ly, cx, cy) && cx == selectedX_ && cy == selectedY_) {
                            dragCandidate_ = true;
                            dragSourceX_ = selectedX_;
                            dragSourceY_ = selectedY_;
                        }
                    }
                } else if (e.button.button == SDL_BUTTON_RIGHT) {
                    selectedX_ = selectedY_ = -1;
                    dragCandidate_ = false;
                }
            } else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP) {
                if (e.button.button == SDL_BUTTON_LEFT) {
                    float lx = 0, ly = 0;
                    toLogical(e.button.x, e.button.y, lx, ly);
                    if (dragCandidate_ && screen_ == Screen::Playing &&
                        !game_.gameOver() && !game_.moveAnim().active) {
                        int cx = 0, cy = 0;
                        if (cellAt(lx, ly, cx, cy) &&
                            !(cx == dragSourceX_ && cy == dragSourceY_) &&
                            game_.canMove(dragSourceX_, dragSourceY_, cx, cy)) {
                            const bool ok = game_.move(dragSourceX_, dragSourceY_, cx, cy);
                            selectedX_ = selectedY_ = -1;
                            if (ok) handleGameEvents();
                        }
                    }
                    dragCandidate_ = false;
                    dragSourceX_ = dragSourceY_ = -1;
                    mouseDown_ = false;
                    if (activeSlider_) {
                        activeSlider_ = 0;
                        saveSettings();
                    }
                }
            }
        }

        const Uint64 now = SDL_GetTicks();
        float dt = float(now - last) / 1000.0f;
        last = now;
        dt = std::min(dt, 0.05f);
        update(dt);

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
        game.tick(0.016f);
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
    const AlsLayout& L = assets_.layout();
    const Cell dst = best.back();
    mouseX_ = float(L.boardX + dst.x * L.cell + L.cell / 2);
    mouseY_ = float(L.boardY + dst.y * L.cell + L.cell / 2);
    return true;
}

int App::rulesTest() {
    int failures = 0;
    auto check = [&](bool cond, const char* what) {
        if (!cond) { std::printf("rules FAIL: %s\n", what); ++failures; }
    };
    auto reg = [](int c) { Piece p; p.kind = PieceKind::Regular; p.color = c; return p; };
    auto two = [](int a, int b) { Piece p; p.kind = PieceKind::TwoColor; p.color = a; p.color2 = b; return p; };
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

    // 5 in a row: 3 points.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugResolve();
        check(g.score() == 3, "5-row = 3");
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
    // Fan blows the first ball outward to the farthest empty cell.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(0, 0, kind(PieceKind::Fan));
        g.debugSet(0, 2, reg(1));
        g.debugResolve();
        check(g.at(0, 8).kind == PieceKind::Regular && g.at(0, 8).color == 1,
              "fan blows ball to far end");
        check(g.at(0, 2).empty(), "fan vacates origin");
    }
    // Bucket repaints the 5x5 area and leaves far pieces alone.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 4; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(4, 0, kind(PieceKind::Bucket));
        g.debugSet(5, 2, reg(1));
        g.debugSet(8, 8, reg(5));
        g.debugResolve();
        check(g.at(4, 0).empty(), "bucket is consumed");
        check(g.at(5, 2).kind == PieceKind::Regular, "bucket repaints near ball");
        check(g.at(8, 8).kind == PieceKind::Regular && g.at(8, 8).color == 5,
              "bucket leaves far ball alone");
    }

    if (failures == 0) std::printf("rules-test OK\n");
    return failures == 0 ? 0 : 1;
}

int App::selfTest() {
    int failures = 0;
    for (const LevelData& level : levels_) {
        Game game;
        game.setSeed(0x12345678u + uint32_t(level.handle));
        game.start(level);

        // Validate the flood-fill/pathfinder against the current board.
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
        if (game.preview().size() != 9) ok = false;
        for (int y = 0; y < Game::N; ++y) {
            for (int x = 0; x < Game::N; ++x) {
                const Piece& p = game.at(x, y);
                if (p.empty()) continue;
                if (p.kind == PieceKind::Regular && (p.color < 0 || p.color > 8)) ok = false;
                if (p.kind == PieceKind::TwoColor && (p.color < 0 || p.color > 8 || p.color2 < 0 || p.color2 > 8)) ok = false;
                if (p.kind == PieceKind::Multiplier && p.mult != 3 && p.mult != 6 && p.mult != 9) ok = false;
                if (p.kind == PieceKind::Fan && p.movable()) ok = false;
            }
        }
        int occupied = 0;
        for (int y = 0; y < Game::N; ++y)
            for (int x = 0; x < Game::N; ++x)
                if (!game.at(x, y).empty()) ++occupied;
        std::printf("mode %d %-22s start=%2d new=%d moves=%4d score=%6d undo=%d time=%d occ=%2d over=%d %s\n",
                    level.handle, level.name.c_str(), level.startBalls, game.nextNewBalls(),
                    game.moves(), game.score(), game.undoLeft(), game.timeLeft(), occupied,
                    game.gameOver() ? 1 : 0, ok ? "ok" : "FAIL");
        if (!ok) ++failures;
    }
    if (failures == 0) std::printf("self-test OK\n");
    return failures == 0 ? 0 : 1;
}

int App::screenshot(const std::string& path, int mode, uint32_t seed, int moves, const std::string& screen) {
    nextSeed_ = seed ? seed : 1;
    if (screen == "menu") {
        screen_ = Screen::Menu;
    } else if (screen == "modes") {
        screen_ = Screen::ModeSelect;
    } else if (screen == "settings") {
        settingsReturn_ = Screen::Menu;
        screen_ = Screen::Settings;
    } else if (screen == "highscores") {
        returnScreen_ = Screen::Menu;
        screen_ = Screen::Highscores;
    } else if (screen == "help") {
        returnScreen_ = Screen::Menu;
        screen_ = Screen::Help;
    } else {
        startGame(mode);
        screen_ = Screen::Playing;
        if (moves > 0) {
            randomMoves(game_, moves, seed ? seed : 12345);
            handleGameEvents();
        }
        if (game_.gameOver()) {
            screen_ = Screen::GameOver;
            gameOverHandled_ = true;
        }
        if (pathDemo_) setupPathDemo();
        if (moveDemo_) {
            if (selectedX_ < 0) setupPathDemo();
            int hx = 0, hy = 0;
            if (cellAt(mouseX_, mouseY_, hx, hy) && selectedX_ >= 0) {
                game_.move(selectedX_, selectedY_, hx, hy);
                game_.updateAnimations(game_.moveAnim().duration * 0.5f);
                selectedX_ = selectedY_ = -1;
                mouseX_ = mouseY_ = -1000;
            }
        }
    }
    buildUI();
    const int lw = logicalWidth();
    const int lh = logicalHeight();
    renderFrame(lw, lh);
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

static void printUsage(const char* argv0) {
    std::printf(
        "Arcade Lines — Open Source Port\n"
        "Usage: %s [options]\n"
        "  --data <dir>        Path to the original Arcade Lines install (or assets/original)\n"
        "  --mode <0-7>        Start mode (default 2)\n"
        "  --seed <n>          Deterministic RNG seed\n"
        "  --fullscreen        Start in fullscreen\n"
        "  --mute              Start muted\n"
        "  --screenshot <file> Render one frame to a BMP and exit\n"
        "  --moves <n>         With --screenshot, play n random legal moves first\n"
        "  --screen <name>     With --screenshot: menu, modes, game, settings, highscores, help\n"
        "  --path-demo         With --screenshot: select a piece and show a light-blue route\n"
        "  --move-demo         With --screenshot: move along a route and capture mid-animation\n"
        "  --selftest          Run headless game-logic checks and exit\n"
        "  --rules-test        Run deterministic scoring/special-piece tests and exit\n"
        "  --help              Show this help\n",
        argv0);
}

int main(int argc, char** argv) {
    std::string dataDir;
    std::string screenshotPath;
    std::string screenshotScreen = "game";
    int mode = 2;
    int moves = 0;
    uint32_t seed = 0;
    bool fullscreen = false;
    bool mute = false;
    bool selfTest = false;
    bool rulesTest = false;
    bool pathDemo = false;
    bool moveDemo = false;

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&](std::string& out) {
            if (i + 1 < argc) out = argv[++i];
        };
        if (a == "--data") next(dataDir);
        else if (a == "--screenshot") next(screenshotPath);
        else if (a == "--screen") next(screenshotScreen);
        else if (a == "--mode") { std::string v; next(v); try { mode = std::stoi(v); } catch (...) {} }
        else if (a == "--moves") { std::string v; next(v); try { moves = std::stoi(v); } catch (...) {} }
        else if (a == "--seed") { std::string v; next(v); try { seed = uint32_t(std::stoul(v)); } catch (...) {} }
        else if (a == "--fullscreen") fullscreen = true;
        else if (a == "--mute") mute = true;
        else if (a == "--selftest") selfTest = true;
        else if (a == "--rules-test") rulesTest = true;
        else if (a == "--path-demo") pathDemo = true;
        else if (a == "--move-demo") moveDemo = true;
        else if (a == "--help" || a == "-h") { printUsage(argv[0]); return 0; }
    }

    App app;
    if (!app.init(dataDir, fullscreen, mute)) {
        app.shutdown();
        return 1;
    }

    if (selfTest) {
        const int rc = app.selfTest();
        app.shutdown();
        return rc;
    }

    if (rulesTest) {
        const int rc = app.rulesTest();
        app.shutdown();
        return rc;
    }

    if (!screenshotPath.empty()) {
        app.setPathDemo(pathDemo);
        app.setMoveDemo(moveDemo);
        const int rc = app.screenshot(screenshotPath, mode, seed, moves, screenshotScreen);
        app.shutdown();
        return rc;
    }

    const int rc = app.run();
    app.shutdown();
    return rc;
}
