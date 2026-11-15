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
#include <ctime>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr int LW = 578;
constexpr int LH = 404;
constexpr int MW = 650; // original TMainForm client size
constexpr int MH = 490;
// The rendered ribbon is deliberately tall enough that, at 1600x1200, the
// set3 canvas lands on the same integer origin as the original (163,177).
constexpr int MENU_BAR_H = 44;
constexpr int MENU_FONT = 14;
constexpr float MENU_ROW_H = 27.0f;
constexpr float MENU_SIDE_PAD = 13.0f;
// Game logic and animation run at a fixed 120 Hz; rendering stays decoupled.
constexpr double FIXED_STEP = 1.0 / 120.0;

enum class Screen {
    Menu,
    Playing,
    Paused,
    GameOver,
    Settings,
    Highscores,
    Statistics,
    Help
};

// A small, data-driven menu tree. The captions and grouping are transcribed
// from the original TMainForm DFM; promotional/trial/registration items are
// intentionally omitted because the port is DRM-free.
struct MenuEntry {
    std::string label;
    int id = 0;
    std::vector<MenuEntry> children;
    bool enabled = true;

    MenuEntry(std::string text, int action,
              std::vector<MenuEntry> submenu = {}, bool isEnabled = true)
        : label(std::move(text)), id(action),
          children(std::move(submenu)), enabled(isEnabled) {}
};

struct MenuHit {
    SDL_FRect rect{};
    std::vector<int> path;
    const MenuEntry* entry = nullptr;
    int depth = 0;
};

struct MenuLayout {
    std::vector<MenuHit> hits;
    std::vector<SDL_FRect> panels;
};

int modeForMenuIndex(int index) {
    // Kids, Easy, Regular, Classic, Difficult, Pro, Custom, TimeBased.
    // Classic maps to the shipped Regular Light Edition level.
    static const int modes[8] = {0, 1, 2, 5, 3, 4, 6, 7};
    return modes[std::clamp(index, 0, 7)];
}

std::vector<MenuEntry> makeMainMenuModel(bool inGame) {
    // Only actions the port actually implements are listed.  The 1.81
    // evaluation build's promotional "More Games" entries, the custom-level
    // editor stub, and the CHM-only help pages are intentionally omitted.
    std::vector<MenuEntry> model = {
        {"Game", 0, {
            {"New Game\tCtrl+N", 1000},
            {"Highscores", 1001},
            {"Statistics", 1003},
            {"Reset Highscores", 1002},
            {"-", 0},
            {"Settings", 1320},
            {"-", 0},
            {"Quit\tCtrl+Q", 1006},
        }},
        {"Game Mode", 0, {
            {"Kids", 1100},
            {"Easy", 1101},
            {"Regular", 1102},
            {"Regular Lite Edition", 1103},
            {"Difficult", 1104},
            {"Pro", 1105},
            {"-", 0},
            {"Custom", 1106},
            {"Time Based", 1107},
        }},
        {"Graphics Settings", 0, {
            {"Graphics Size", 0, {
                {"Small", 1300},
                {"Medium", 1301},
                {"Big", 1302},
            }},
            {"Style", 0, {
                {"Standard", 1310},
            }},
        }},
        {"Sound Volume", 0, {
            {"Music", 0, {
                {"Off", 1400}, {"10%", 1401}, {"20%", 1402}, {"30%", 1403},
                {"40%", 1404}, {"50%", 1405}, {"60%", 1406}, {"70%", 1407},
                {"80%", 1408}, {"90%", 1409}, {"Full", 1410},
            }},
            {"Special FX", 0, {
                {"Off", 1500}, {"10%", 1501}, {"20%", 1502}, {"30%", 1503},
                {"40%", 1504}, {"50%", 1505}, {"60%", 1506}, {"70%", 1507},
                {"80%", 1508}, {"90%", 1509}, {"Full", 1510},
            }},
        }},
        {"Help", 0, {
            {"How To Play", 1600},
            {"Strategy Hints", 1601},
            {"Detailed Game Rules", 1602},
            {"About Arcade Lines", 1603},
        }},
    };
    if (inGame) {
        auto& game = model[0].children;
        game.insert(game.begin() + 1, {"Pause / Resume\tEsc", 1012});
        game.insert(game.begin() + 2, {"Main Menu", 1013});
        game.insert(game.begin() + 3, {"-", 0});
    }
    return model;
}

const std::vector<MenuEntry>& mainMenuModel(bool inGame) {
    // Static storage keeps the MenuHit pointers valid while a popup is open.
    static const std::vector<MenuEntry> menu = makeMainMenuModel(false);
    static const std::vector<MenuEntry> game = makeMainMenuModel(true);
    return inGame ? game : menu;
}

bool inGameMenuScreen(Screen screen) {
    return screen == Screen::Playing || screen == Screen::Paused ||
           screen == Screen::GameOver;
}

std::string menuDisplayLabel(const std::string& label) {
    std::string out;
    for (char c : label) {
        if (c == '\t') break;
        if (c == '&') continue;
        out.push_back(c);
    }
    return out;
}

std::string menuShortcut(const std::string& label) {
    const size_t tab = label.find('\t');
    return tab == std::string::npos ? std::string() : label.substr(tab + 1);
}

struct UIButton {
    SDL_FRect rect{};
    std::string label;
    int id = 0;
    int size = 14;
    bool visible = true;
    bool checked = false;
    // 0 = legacy panel button, 1 = primary menu action, 2 = secondary menu
    // action, 3 = compact arrow/mode control, 4 = classic game-over bevel,
    // 5 = radio button.
    int style = 0;
};

struct UISlider {
    SDL_FRect rect{};
    int id = 0;
    float* value = nullptr;
};

// The original TGameOverForm is a 333x268 VCL dialog: a 320x119 bitmap at
// (8,8), two label rows, and OK / More Statistics buttons at (128,240) and
// (216,240).  Keep that composition but derive every rectangle from the game
// canvas so the modal scales with set1/set2/set3 instead of staying 333 px.
struct GameOverRects {
    SDL_FRect panel{};
    SDL_FRect image{};
    SDL_FRect label4{};
    SDL_FRect label10{};
    SDL_FRect label1{};
    SDL_FRect label2{};
    SDL_FRect ok{};
    SDL_FRect more{};
    float scale = 1.0f;
    int labelSize = 11;
    int bodySize = 13;
    int buttonSize = 11;
};

struct HighscoreEntry {
    int score = 0;
    std::string name;
    std::string date;
};

// THighScoreForm is a 626x410 VCL dialog.  The port keeps the two list panes,
// difficulty radios, date filter, and DFM button strip, scaled to the launcher
// logical canvas.  The internet pane is shown but stays offline.
struct HighscoreRects {
    SDL_FRect panel{};
    SDL_FRect localPanel{};
    SDL_FRect internetPanel{};
    SDL_FRect difficultyPanel{};
    SDL_FRect datePanel{};
    SDL_FRect localTitle{};
    SDL_FRect localHelp{};
    SDL_FRect localList{};
    SDL_FRect internetTitle{};
    SDL_FRect internetHelp{};
    SDL_FRect internetList{};
    SDL_FRect difficultyLabel{};
    SDL_FRect difficultyCaption{};
    SDL_FRect modeRadios[8]{};
    SDL_FRect dateCaption{};
    SDL_FRect thisMonth{};
    SDL_FRect allTime{};
    SDL_FRect ok{};
    SDL_FRect download{};
    SDL_FRect help{};
    float scale = 1.0f;
    int titleSize = 13;
    int bodySize = 10;
    int listSize = 10;
    int buttonSize = 11;
    int radioSize = 10;
};

bool pointInRect(float x, float y, const SDL_FRect& r) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

bool fileExists(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return f.good();
}

std::string localDate(const char* format) {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char buf[32] = {0};
    std::strftime(buf, sizeof(buf), format, &tm);
    return buf;
}

std::string currentDate() { return localDate("%Y-%m-%d"); }
std::string currentMonth() { return localDate("%Y-%m"); }

std::string defaultPlayerName() {
    const char* name = std::getenv("USER");
    if (!name || !*name) name = std::getenv("USERNAME");
    return name && *name ? std::string(name) : std::string("Player");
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
    // The original centres the canvas on integer pixel boundaries.  A
    // fractional origin (e.g. 163.5 at 1600x1200, because the set3 frame is
    // 1273 px wide) makes NEAREST sampling duplicate/drop a source column.
    t.ox = std::floor((float(outW) - float(w) * t.scale) * 0.5f);
    t.oy = std::floor((float(outH) - float(h) * t.scale) * 0.5f);
    return t;
}

} // namespace

// Resolved sprites for the current graphics set.  Building these names once at
// load time keeps the 81-cell board draw free of per-ball string and map work.
struct SpriteCache {
    Sprite regular[9];
    Sprite twoColor[3];
    Sprite multiplier[3];
    Sprite propeller[5];
    Sprite explosion[14];
    Sprite joker;
    Sprite dynamite;
    Sprite paintBucket;
    Sprite hourglass;
    Sprite magnet;
    Sprite empty;
    Sprite title;
};

// Launcher geometry is derived from the current logical canvas, so the same
// composition fills a 4:3 window and a wide 16:9/21:9 window without a fixed
// 650x490 postage stamp.  The two-column form is used when there is room.
struct MenuRects {
    SDL_FRect splash{};
    SDL_FRect glow{};
    SDL_FRect primary{};
    SDL_FRect secondary[5]{};
    SDL_FRect modePanel{};
    SDL_FRect prev{};
    SDL_FRect next{};
    SDL_FRect modeHit{};
    SDL_FRect orbs[4]{};
};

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
    void setMenuPath(const std::vector<int>& path) { menuPath_ = path; }
    void activateMenuForTest(int id) { activateMenu(id); }

private:
    bool loadFonts();
    void loadSettings();
    void saveSettings();
    void loadHighscores();
    void saveHighscores();
    void saveSession();
    bool loadSession();
    void clearSession();
    std::string sessionPath() const;
    void applySettings();
    void startGame(int index);
    void handleGameEvents();
    void update(float dt);
    void render();
    void renderFrame(int w, int h);
    void presentFrame(int w, int h);
    void ensureFrame(int w, int h);
    void ensureGameFrame(int w, int h);
    void ensurePathLayer(int w, int h);
    bool ribbonInset() const;
    int logicalWidth() const;
    int logicalHeight() const;
    float renderScale() const;
    float ribbonScale() const;
    int frameWidth() const {
        int outW = 0;
        int outH = 0;
        if (renderer_) SDL_GetRenderOutputSize(renderer_, &outW, &outH);
        if (outW > 0) return outW;
        return int(std::lround(float(logicalWidth()) * renderScale()));
    }
    int frameHeight() const {
        int outW = 0;
        int outH = 0;
        if (renderer_) SDL_GetRenderOutputSize(renderer_, &outW, &outH);
        if (outH > 0) return outH;
        return int(std::lround(float(logicalHeight()) * renderScale()));
    }
    TTF_Font* fontFor(int size);
    void toLogical(float wx, float wy, float& lx, float& ly) const;
    void buildUI();
    void drawBackground();
    void drawPanel(float x, float y, float w, float h);
    void drawGradientRect(float x, float y, float w, float h,
                          SDL_Color top, SDL_Color bottom);
    void drawMenuOrb(const char* sprite, float x, float y, float size, Uint8 alpha);
    MenuRects menuRects() const;
    void drawMenu();
    void drawMenuBar();
    bool menuBarVisible() const;
    void drawMenuLabel(const std::string& label, float x, float y, int size, SDL_Color color);
    void drawStatistics();
    MenuLayout buildMenuLayout();
    void layoutMenuBar();
    void handleMenuMotion(float mx, float my);
    bool handleMenuClick(float mx, float my);
    void activateMenu(int id);
    void closeMenus();
    bool menuChecked(int id) const;
    void applyWindowSize();
    void refreshDisplayMetrics();
    void setGraphicsSize(int set);
    void drawGame();
    void drawPaused();
    void drawGameOver();
    GameOverRects gameOverRects() const;
    HighscoreRects highscoreRects() const;
    void drawSettings();
    void drawHighscores();
    void drawHelp();
    void drawButtons();
    void drawButton(const UIButton& b);
    void drawSliders();
    void drawPiece(const Piece& p, float x, float y, float scale);
    void drawDissolveSparkle(float cx, float cy, float u);
    void drawMovePath(const std::vector<Cell>& path);
    void drawCellHighlight(int x, int y, SDL_Color color, bool fill);
    void drawBoardPiece(int x, int y, const Piece& p);
    void drawHud();
    void drawText(const std::string& text, float x, float y, int size, SDL_Color color, int align = 0);
    void drawTextShadow(const std::string& text, float x, float y, int size, SDL_Color color, int align = 0);
    void drawBitmapText(const std::string& text, float x, float y, float scale, SDL_Color color);
    void drawBitmapTextOutlined(const std::string& text, float x, float y, float scale,
                                SDL_Color fill, SDL_Color outline);
    float bitmapWidth(const std::string& text, float scale);
    float bitmapHeight(const std::string& text, float scale);
    float textWidth(const std::string& text, int size);
    SDL_Texture* textTexture(const std::string& text, int size, SDL_Color color);
    void buildSpriteCache();
    const Sprite* pieceSprite(const Piece& p) const;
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
    // The playing canvas is rendered into its own native-size target, then
    // composited below the always-visible ribbon.  Keeping it separate means
    // the set3 renderer and its pixel alignment are untouched.
    SDL_Texture* gameFrame_ = nullptr;
    int gameFrameW_ = 0;
    int gameFrameH_ = 0;
    // The route preview is accumulated on a transparent layer and composited
    // once, so overlapping translucent segments do not darken at the joints.
    SDL_Texture* pathLayer_ = nullptr;
    int pathLayerW_ = 0;
    int pathLayerH_ = 0;
    int viewW_ = LW;
    int viewH_ = LH;
    // The game canvas is presented at native size, centred below the ribbon.
    // These are output pixels, used by toLogical() and renderFrame().
    int gameOriginX_ = 0;
    int gameOriginY_ = 0;
    float textScale_ = 1.0f;
    Assets assets_;
    SpriteCache sprites_;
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
    Screen lastScreen_ = Screen::Menu;
    int selectedLevel_ = 2;
    int helpPage_ = 0;
    std::vector<int> menuPath_;
    std::vector<SDL_FRect> menuTopRects_;
    int maxDisplayW_ = 0;
    int maxDisplayH_ = 0;
    SDL_DisplayID displayID_ = 0;
    float displayScale_ = 1.0f;
    // Integer UI scale for the launcher/dialogs.  The game canvas is never
    // scaled here: it keeps its native pixel size and is presented with an
    // integer nearest-neighbour transform.
    int uiScale_ = 1;
    int preferredSet_ = 0;
    bool autosave_ = false;
    bool showHints_ = false;
    int selectedX_ = -1;
    int selectedY_ = -1;
    int dragSourceX_ = -1;
    int dragSourceY_ = -1;
    bool dragCandidate_ = false;
    bool gameOverHandled_ = false;
    bool sessionDirty_ = false;
    bool running_ = true;

    float mouseX_ = 0;
    float mouseY_ = 0;
    bool mouseDown_ = false;
    float animTime_ = 0;
    // Combo multiplier pop-in.  The original creates the multiplier text with
    // a short transform animation; a raw swap reads as a flicker.
    int comboDisplay_ = 0;
    float comboIn_ = 1.0f;
    float comboOut_ = 0.0f;
    uint32_t nextSeed_ = 1;

    std::string dataDir_;
    std::string fontPath_;
    std::string prefPath_;
    std::string statusMessage_;

    float musicVolume_ = 0.40f;
    float sfxVolume_ = 0.70f;
    bool musicOn_ = true;
    bool sfxOn_ = true;
    // --mute is a transient command-line override.  It must not be written to
    // settings.txt, otherwise a single headless/test run permanently silences
    // the user's soundtrack.
    bool mute_ = false;
    bool fullscreen_ = false;
    bool colorblind_ = false;
    bool reducedMotion_ = false;
    bool pathDemo_ = false;
    bool moveDemo_ = false;

    std::map<int, std::vector<HighscoreEntry>> highscores_;
    int highscoreMode_ = 2;
    bool highscoreThisMonth_ = false;
    std::string highscoreNotice_;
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
    // set2, or set1 before any native-size textures are built.  This uses the
    // window's current display and its DPI scale, not the primary display.
    refreshDisplayMetrics();

    std::string assetError;
    assets_.load(renderer_, dataDir_, &assetError, maxDisplayW_, maxDisplayH_, preferredSet_);
    buildSpriteCache();
    statusMessage_ = assetError;
    if (dataDir_.empty()) {
        statusMessage_ = "Original Arcade Lines data not found. Using placeholder art and built-in mode parameters.";
    }

    audio_.init(assets_);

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

    // The saved graphics size may differ from the automatic choice made before
    // settings were available, so reload once with the user's preference.
    if (preferredSet_ != 0 && preferredSet_ != assets_.layout().sizeSet) {
        audio_.shutdown();
        assets_.load(renderer_, dataDir_, &assetError, maxDisplayW_, maxDisplayH_, preferredSet_);
        buildSpriteCache();
        statusMessage_ = assetError;
        audio_.init(assets_);
    }

    mute_ = mute;
    if (fullscreen) fullscreen_ = true;
    if (std::getenv("ARCADELINES_DEBUG_AUDIO")) {
        std::fprintf(stderr,
                     "[audio] settings: music_on=%d music_volume=%.2f sfx_on=%d sfx_volume=%.2f mute=%d\n",
                     musicOn_ ? 1 : 0, double(musicVolume_), sfxOn_ ? 1 : 0,
                     double(sfxVolume_), mute_ ? 1 : 0);
    }
    applySettings();
    nextSeed_ = uint32_t(SDL_GetTicks());
    lastScreen_ = screen_;

    if (!levels_.empty()) {
        selectedLevel_ = std::clamp(selectedLevel_, 0, int(levels_.size()) - 1);
        // Restore an interrupted game if one exists, but always open on the
        // launcher.  The primary action becomes Resume Game in that case.
        loadSession();
        sessionDirty_ = false;
        screen_ = Screen::Menu;
        SDL_SetWindowTitle(window_, "Arcade Lines");
        applyWindowSize();
    }
    return true;
}

void App::shutdown() {
    saveSession();
    saveSettings();
    saveHighscores();
    audio_.shutdown();
    for (auto& [k, tex] : textCache_) SDL_DestroyTexture(tex);
    textCache_.clear();
    for (auto& [k, font] : fonts_) TTF_CloseFont(font);
    fonts_.clear();
    if (pathLayer_) SDL_DestroyTexture(pathLayer_);
    pathLayer_ = nullptr;
    if (gameFrame_) SDL_DestroyTexture(gameFrame_);
    gameFrame_ = nullptr;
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
            else if (k == "graphics_set") preferredSet_ = std::stoi(v);
            else if (k == "autosave") autosave_ = std::stoi(v) != 0;
            else if (k == "show_hints") showHints_ = std::stoi(v) != 0;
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
    f << "graphics_set=" << preferredSet_ << "\n";
    f << "autosave=" << (autosave_ ? 1 : 0) << "\n";
    f << "show_hints=" << (showHints_ ? 1 : 0) << "\n";
}

void App::applySettings() {
    audio_.setMusicVolume((!mute_ && musicOn_) ? musicVolume_ : 0.0f);
    audio_.setSfxVolume((!mute_ && sfxOn_) ? sfxVolume_ : 0.0f);
    SDL_SetWindowFullscreen(window_, fullscreen_);
    applyWindowSize();
}

void App::refreshDisplayMetrics() {
    if (!window_) return;
    displayID_ = SDL_GetDisplayForWindow(window_);
    if (!displayID_) displayID_ = SDL_GetPrimaryDisplay();
    displayScale_ = SDL_GetWindowDisplayScale(window_);
    if (!(displayScale_ > 0.0f)) displayScale_ = 1.0f;

    SDL_Rect bounds{0, 0, 0, 0};
    if (SDL_GetDisplayUsableBounds(displayID_, &bounds) && bounds.w > 0 && bounds.h > 0) {
        // Asset selection compares against native skin pixels, so convert the
        // logical usable area to physical pixels using the window's DPI scale.
        maxDisplayW_ = std::max(320, int(float(bounds.w) * displayScale_) - 64);
        maxDisplayH_ = std::max(240, int(float(bounds.h) * displayScale_) - 64);
        // The launcher and dialogs are laid out at 650x490 logical pixels.
        // Pick the largest integer scale that fits the usable display so the
        // UI grows with the screen instead of being a fixed postage stamp.
        const int fitW = int(float(bounds.w) * displayScale_) / MW;
        const int fitH = int(float(bounds.h) * displayScale_) / MH;
        uiScale_ = std::clamp(std::min(fitW, fitH), 1, 4);
    }
    if (std::getenv("ARCADELINES_DEBUG_DISPLAY")) {
        std::fprintf(stderr,
                     "display=%u scale=%.2f usable=%dx%d+%d+%d max=%dx%d ui=%d\n",
                     unsigned(displayID_), displayScale_, bounds.w, bounds.h,
                     bounds.x, bounds.y, maxDisplayW_, maxDisplayH_, uiScale_);
    }
}

void App::applyWindowSize() {
    if (!window_) return;
    const int w = logicalWidth();
    const int h = logicalHeight();

    // The original maximises its window and centres the selected skin inside
    // the client area; it does not resize the window to the skin.  Match that
    // by filling the usable display and letting computeViewTransform() centre
    // the logical frame at an integer scale.
    if (!fullscreen_) {
        // Use the display the window is actually on.  Using the primary
        // display here made a window dragged to a secondary monitor jump back
        // to the primary monitor's size/position.
        SDL_DisplayID display = SDL_GetDisplayForWindow(window_);
        if (!display) display = displayID_ ? displayID_ : SDL_GetPrimaryDisplay();

        SDL_Rect bounds{0, 0, 0, 0};
        if (SDL_GetDisplayUsableBounds(display, &bounds) &&
            bounds.w > 0 && bounds.h > 0) {
            SDL_SetWindowSize(window_, bounds.w, bounds.h);
            SDL_SetWindowPosition(window_, bounds.x, bounds.y);
        } else {
            int scale = 1;
            if (maxDisplayW_ > 0 && maxDisplayH_ > 0) {
                scale = std::max(1, std::min(maxDisplayW_ / std::max(1, w),
                                             maxDisplayH_ / std::max(1, h)));
                scale = std::min(scale, 2);
            }
            SDL_SetWindowSize(window_, w * scale, h * scale);
            SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
    }
    // Offscreen capture and the first rendered frame must see the new size;
    // without a window manager the resize request is otherwise still pending.
    SDL_SyncWindow(window_);
    SDL_SetWindowMinimumSize(window_, std::min(w, 640), std::min(h, 480));
}

void App::setGraphicsSize(int set) {
    set = std::clamp(set, 1, 3);
    if (preferredSet_ == set && assets_.layout().sizeSet == set) return;
    preferredSet_ = set;
    audio_.shutdown();
    std::string err;
    assets_.load(renderer_, dataDir_, &err, maxDisplayW_, maxDisplayH_, set);
    buildSpriteCache();
    statusMessage_ = err;
    audio_.init(assets_);
    applySettings();
    saveSettings();
}

std::string App::sessionPath() const {
    return prefPath_.empty() ? std::string() : prefPath_ + "session.txt";
}

void App::clearSession() {
    const std::string path = sessionPath();
    if (!path.empty()) std::remove(path.c_str());
}

void App::saveSession() {
    if (prefPath_.empty() || levels_.empty()) return;
    // Do not capture a half-finished move.  The previous autosave is still a
    // valid resume point and will be replaced when the animation settles.
    if (game_.moveAnim().active) return;
    if (game_.moves() <= 0 || game_.gameOver()) {
        clearSession();
        return;
    }

    const std::string path = sessionPath();
    std::ofstream f(path, std::ios::trunc);
    if (!f) return;

    // The launcher's mode selector can differ from the mode of the game that
    // is actually in progress.  Persist the game's own level, not the
    // selector's, or a resume would restore the board under the wrong rules.
    int levelIndex = selectedLevel_;
    for (int i = 0; i < int(levels_.size()); ++i) {
        if (levels_[i].handle == game_.level().handle) {
            levelIndex = i;
            break;
        }
    }

    f << "ALPORT 1\n";
    f << levelIndex << ' ' << nextSeed_ << '\n';
    if (!game_.saveState(f)) {
        f.close();
        clearSession();
    }
}

bool App::loadSession() {
    const std::string path = sessionPath();
    if (path.empty() || levels_.empty()) return false;
    std::ifstream f(path);
    if (!f) return false;

    std::string magic;
    int version = 0;
    int level = -1;
    uint32_t nextSeed = 1;
    if (!(f >> magic >> version) || magic != "ALPORT" || version != 1 ||
        !(f >> level >> nextSeed) || level < 0 || level >= int(levels_.size())) {
        clearSession();
        return false;
    }

    selectedLevel_ = level;
    nextSeed_ = nextSeed;
    game_.start(levels_[selectedLevel_]);
    if (!game_.loadState(f) || game_.gameOver() || game_.moves() <= 0) {
        clearSession();
        return false;
    }
    return true;
}

void App::loadHighscores() {
    highscores_.clear();
    if (prefPath_.empty()) return;
    std::ifstream f(prefPath_ + "highscores.txt");
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        HighscoreEntry entry;
        int mode = 0;
        if (line.find('\t') != std::string::npos) {
            // mode<TAB>score<TAB>name<TAB>date.  Names may contain spaces.
            std::istringstream ss(line);
            std::string modeText, scoreText;
            if (!std::getline(ss, modeText, '\t') ||
                !std::getline(ss, scoreText, '\t')) {
                continue;
            }
            try {
                mode = std::stoi(modeText);
                entry.score = std::stoi(scoreText);
            } catch (...) {
                continue;
            }
            std::getline(ss, entry.name, '\t');
            std::getline(ss, entry.date);
        } else {
            // Legacy 1.0 format: "mode score".
            std::istringstream ss(line);
            if (!(ss >> mode >> entry.score)) continue;
        }
        if (entry.name.empty()) entry.name = "Player";
        highscores_[mode].push_back(std::move(entry));
    }
    for (auto& [m, v] : highscores_) {
        std::sort(v.begin(), v.end(), [](const HighscoreEntry& a, const HighscoreEntry& b) {
            return a.score > b.score;
        });
        if (v.size() > 10) v.resize(10);
    }
}

void App::saveHighscores() {
    if (prefPath_.empty()) return;
    std::ofstream f(prefPath_ + "highscores.txt");
    for (const auto& [mode, v] : highscores_) {
        for (const HighscoreEntry& e : v) {
            f << mode << '\t' << e.score << '\t' << e.name << '\t' << e.date << '\n';
        }
    }
}

void App::addHighscore(int mode, int score) {
    if (score <= 0) return;
    auto& v = highscores_[mode];
    v.push_back(HighscoreEntry{score, defaultPlayerName(), currentDate()});
    std::sort(v.begin(), v.end(), [](const HighscoreEntry& a, const HighscoreEntry& b) {
        return a.score > b.score;
    });
    if (v.size() > 10) v.resize(10);
    saveHighscores();
}

int App::bestScore(int mode) const {
    auto it = highscores_.find(mode);
    return it == highscores_.end() || it->second.empty() ? 0 : it->second.front().score;
}

void App::startGame(int index) {
    if (levels_.empty()) return;
    clearSession();
    sessionDirty_ = false;
    selectedLevel_ = std::clamp(index, 0, int(levels_.size()) - 1);
    game_.setSeed(nextSeed_);
    nextSeed_ = nextSeed_ * 1664525u + 1013904223u;
    game_.start(levels_[selectedLevel_]);
    comboDisplay_ = 0;
    comboIn_ = 1.0f;
    comboOut_ = 0.0f;
    selectedX_ = selectedY_ = -1;
    gameOverHandled_ = false;
    screen_ = Screen::Playing;
    closeMenus();
    const std::string title = "Arcade Lines — " + levels_[selectedLevel_].name;
    SDL_SetWindowTitle(window_, title.c_str());
    applyWindowSize();
}

void App::handleGameEvents() {
    const std::vector<Game::Event> events = game_.takeEvents();
    if (!events.empty()) sessionDirty_ = true;
    for (Game::Event e : events) {
        switch (e) {
        // Selection and movement are silent in the original.  The ball sound
        // belongs to injection (spawn) and removal, not to dragging a ball.
        case Game::Event::Move: break;
        case Game::Event::Spawn: audio_.play("plop", 0.85f); break;
        case Game::Event::Clear: audio_.play("plop_away", 0.85f); break;
        case Game::Event::Explosion: audio_.play("explode", 0.80f); break;
        case Game::Event::Combo: audio_.play("combo", 0.65f); break;
        case Game::Event::Propeller: audio_.play("fan", 0.75f); break;
        case Game::Event::Hourglass: audio_.play("hourglass", 0.75f); break;
        case Game::Event::PaintBucket: audio_.play("splash", 0.75f); break;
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
    // Save once the move animation has settled, so a resumed game never
    // starts with a piece stranded between two cells.  Only write when
    // something actually changed; this used to rewrite the whole session on
    // every frame.
    if (sessionDirty_ && !game_.moveAnim().active) {
        saveSession();
        sessionDirty_ = false;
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
        auto menuButton = [&](float x, float y, float w, float h,
                              const std::string& label, int id, int size, int style) {
            addButton(x, y, w, h, label, id, size);
            buttons_.back().style = style;
        };

        const bool canResume = game_.moves() > 0 && !game_.gameOver() &&
                               !levels_.empty() &&
                               game_.level().handle == levels_[selectedLevel_].handle;
        const MenuRects r = menuRects();
        const float H = float(std::max(1, logicalHeight()));
        menuButton(r.primary.x, r.primary.y, r.primary.w, r.primary.h,
                   canResume ? "Resume Game" : "New Game",
                   2000, std::max(12, int(std::lround(H * 0.041f))), 1);

        static const char* labels[5] = {
            "Highscores", "Statistics", "How To Play", "Settings", "Quit"
        };
        static const int ids[5] = {2001, 2002, 2003, 2004, 2005};
        for (int i = 0; i < 5; ++i) {
            const SDL_FRect& b = r.secondary[i];
            menuButton(b.x, b.y, b.w, b.h, labels[i], ids[i],
                       std::max(9, int(std::lround(H * 0.022f))), 2);
        }

        const int arrowSize = std::max(10, int(std::lround(H * 0.035f)));
        menuButton(r.prev.x, r.prev.y, r.prev.w, r.prev.h, "<", 2010, arrowSize, 3);
        menuButton(r.next.x, r.next.y, r.next.w, r.next.h, ">", 2011, arrowSize, 3);

        // The mode name itself opens the full Game Mode menu, so the launcher
        // and the ribbon stay in sync.
        addButton(r.modeHit.x, r.modeHit.y, r.modeHit.w, r.modeHit.h, "", 2012, 12);
        buttons_.back().visible = false;
        break;
    }
    case Screen::Playing: {
        // With the original skin the layout sheet supplies the HUD captions
        // and sound/music buttons. Do not paint modern buttons on top of it;
        // the sprites themselves become invisible clickable hotspots.
        if (!assets_.hasOriginalArt()) {
            addButton(10, 264, 132, 26, "Undo", 300, 14);
            addButton(10, 296, 132, 26, "Pause", 301, 14);
            addButton(10, 328, 132, 26, "Menu", 302, 14);
            addButton(10, 360, 62, 26, sfxOn_ ? "SFX On" : "SFX Off", 303, 12);
            addButton(78, 360, 64, 26, musicOn_ ? "Music On" : "Music Off", 304, 12);
        } else {
            const AlsLayout& L = assets_.layout();
            auto addHotspot = [&](const char* name, int x, int y, int id) {
                Sprite s = assets_.sprite(name);
                if (!s.valid) return;
                addButton(float(x), float(y), s.src.w, s.src.h, "", id, 12);
                buttons_.back().visible = false;
            };
            addHotspot(sfxOn_ ? "soundbutton_enabled" : "soundbutton_disabled",
                       L.soundButtonX, L.soundButtonY, 303);
            addHotspot(musicOn_ ? "musicbutton_enabled" : "musicbutton_disabled",
                       L.musicButtonX, L.musicButtonY, 304);
        }
        break;
    }
    case Screen::Paused:
        // No custom low-resolution buttons.  The toolbar is live while
        // paused; Esc resumes.
        break;
    case Screen::GameOver: {
        const GameOverRects r = gameOverRects();
        addButton(r.ok.x, r.ok.y, r.ok.w, r.ok.h, "OK", 510, r.buttonSize);
        addButton(r.more.x, r.more.y, r.more.w, r.more.h, "More Statistics", 511,
                  r.buttonSize);
        for (UIButton& b : buttons_) b.style = 4;
        break;
    }
    case Screen::Settings: {
        const float W = float(std::max(1, logicalWidth()));
        const float H = float(std::max(1, logicalHeight()));
        const float bw = W * 0.44f;
        const float bh = H * 0.070f;
        const float bx = (W - bw) * 0.5f;
        const int size = std::max(10, int(std::lround(H * 0.029f)));
        addButton(bx, H * 0.30f, bw, bh,
                  fullscreen_ ? "Fullscreen: On" : "Fullscreen: Off", 603, size);
        addButton(bx, H * 0.42f, bw, bh,
                  colorblind_ ? "Colorblind: On" : "Colorblind: Off", 604, size);
        addButton(bx, H * 0.54f, bw, bh,
                  reducedMotion_ ? "Reduced Motion: On" : "Reduced Motion: Off", 605, size);
        addButton((W - W * 0.28f) * 0.5f, H * 0.82f, W * 0.28f, H * 0.070f,
                  "Back", 600, size);
        for (UIButton& b : buttons_) b.style = 2;
        break;
    }
    case Screen::Highscores: {
        const HighscoreRects r = highscoreRects();
        static const char* modeLabels[8] = {
            "Kid's Mode", "Easy", "regular", "difficult",
            "pro", "Normal Light", "Custom", "time-based",
        };
        for (int handle = 0; handle < 8; ++handle) {
            const SDL_FRect& b = r.modeRadios[handle];
            addButton(b.x, b.y, b.w, b.h, modeLabels[handle], 1700 + handle,
                      r.radioSize);
            buttons_.back().style = 5;
            buttons_.back().checked = highscoreMode_ == handle;
        }
        addButton(r.thisMonth.x, r.thisMonth.y, r.thisMonth.w, r.thisMonth.h,
                  "This month's best Highscores", 1710, r.radioSize);
        buttons_.back().style = 5;
        buttons_.back().checked = highscoreThisMonth_;
        addButton(r.allTime.x, r.allTime.y, r.allTime.w, r.allTime.h,
                  "All-time Greatest Highscores", 1711, r.radioSize);
        buttons_.back().style = 5;
        buttons_.back().checked = !highscoreThisMonth_;

        addButton(r.ok.x, r.ok.y, r.ok.w, r.ok.h, "OK", 700, r.buttonSize);
        addButton(r.download.x, r.download.y, r.download.w, r.download.h,
                  "Download Highscores from the Website", 1721, r.buttonSize);
        addButton(r.help.x, r.help.y, r.help.w, r.help.h, "Help", 1722,
                  r.buttonSize);
        for (UIButton& b : buttons_) {
            if (b.style == 0) b.style = 4;
        }
        break;
    }
    case Screen::Statistics:
    case Screen::Help: {
        const float W = float(std::max(1, logicalWidth()));
        const float H = float(std::max(1, logicalHeight()));
        addButton((W - W * 0.28f) * 0.5f, H * 0.84f, W * 0.28f, H * 0.070f,
                  "Back", 700, std::max(10, int(std::lround(H * 0.029f))));
        buttons_.back().style = 2;
        break;
    }
    }
}

void App::onButton(int id) {
    // Launcher actions.
    if (id == 2000) {
        const bool canResume = game_.moves() > 0 && !game_.gameOver() &&
                               !levels_.empty() &&
                               game_.level().handle == levels_[selectedLevel_].handle;
        if (canResume) {
            screen_ = Screen::Playing;
            applyWindowSize();
        } else {
            startGame(selectedLevel_);
        }
        return;
    }
    if (id == 2001) {
        returnScreen_ = Screen::Menu;
        highscoreMode_ = levels_.empty() ? 2 : levels_[selectedLevel_].handle;
        highscoreNotice_.clear();
        screen_ = Screen::Highscores;
        applyWindowSize();
        return;
    }
    if (id == 2002) {
        returnScreen_ = Screen::Menu;
        screen_ = Screen::Statistics;
        applyWindowSize();
        return;
    }
    if (id == 2003) {
        returnScreen_ = Screen::Menu;
        helpPage_ = 0;
        screen_ = Screen::Help;
        applyWindowSize();
        return;
    }
    if (id == 2004) {
        settingsReturn_ = Screen::Menu;
        screen_ = Screen::Settings;
        applyWindowSize();
        return;
    }
    if (id == 2005) {
        running_ = false;
        return;
    }
    if (id == 2010 || id == 2011) {
        if (!levels_.empty()) {
            const int n = int(levels_.size());
            selectedLevel_ = (selectedLevel_ + (id == 2011 ? 1 : n - 1)) % n;
            statusMessage_ = "Game Mode: " + levels_[selectedLevel_].name;
        }
        return;
    }
    if (id == 2012) {
        menuPath_ = {1};
        return;
    }

    if (id == 300) {
        if (game_.undo()) {
            audio_.play("plop_away", 0.85f);
            sessionDirty_ = true;
        } else {
            audio_.play("error", 0.4f);
        }
        return;
    }
    if (id == 301) { screen_ = Screen::Paused; return; }
    if (id == 302) { screen_ = Screen::Menu; applyWindowSize(); return; }
    if (id == 303) {
        sfxOn_ = !sfxOn_;
        if (sfxOn_ && sfxVolume_ <= 0.001f) sfxVolume_ = 0.70f;
        applySettings();
        saveSettings();
        return;
    }
    if (id == 304) {
        musicOn_ = !musicOn_;
        if (musicOn_ && musicVolume_ <= 0.001f) musicVolume_ = 0.40f;
        applySettings();
        saveSettings();
        return;
    }

    if (id == 400) { screen_ = Screen::Playing; applyWindowSize(); return; }
    if (id == 401) { settingsReturn_ = Screen::Paused; screen_ = Screen::Settings; applyWindowSize(); return; }
    if (id == 402) { screen_ = Screen::Menu; applyWindowSize(); return; }

    if (id == 510) {
        // OK closes the modal and returns to the finished board, matching the
        // original dialog.  The board ignores clicks because game_.gameOver()
        // is still set; Game > New Game starts the next run.
        screen_ = Screen::Playing;
        applyWindowSize();
        return;
    }
    if (id == 511) {
        returnScreen_ = Screen::GameOver;
        screen_ = Screen::Statistics;
        applyWindowSize();
        return;
    }

    if (id == 600) { screen_ = settingsReturn_; applyWindowSize(); return; }
    if (id == 603) { fullscreen_ = !fullscreen_; applySettings(); saveSettings(); return; }
    if (id == 604) { colorblind_ = !colorblind_; saveSettings(); return; }
    if (id == 605) { reducedMotion_ = !reducedMotion_; saveSettings(); return; }

    if (id >= 1700 && id <= 1707) {
        highscoreMode_ = id - 1700;
        highscoreNotice_.clear();
        return;
    }
    if (id == 1710) { highscoreThisMonth_ = true; return; }
    if (id == 1711) { highscoreThisMonth_ = false; return; }
    if (id == 1721) {
        highscoreNotice_ = "Internet highscores are not available in the open-source port.";
        return;
    }
    if (id == 1722) {
        returnScreen_ = Screen::Highscores;
        helpPage_ = 0;
        screen_ = Screen::Help;
        applyWindowSize();
        return;
    }

    if (id == 700) { screen_ = returnScreen_; applyWindowSize(); return; }
}

bool App::cellAt(float mx, float my, int& cx, int& cy) const {
    const AlsLayout& L = assets_.layout();
    // Window coordinates include the rendered ribbon above the game canvas.
    // Board coordinates start at the canvas origin.
    if (ribbonInset()) my -= float(MENU_BAR_H);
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
    if (menuBarVisible() && handleMenuClick(mx, my)) return;
    // Buttons on the game screens live in canvas coordinates, below the
    // always-visible ribbon.  Menu/settings/highscore buttons use the full
    // logical frame.
    const float buttonY = my - (ribbonInset() ? float(MENU_BAR_H) : 0.0f);
    for (const UIButton& b : buttons_) {
        if (pointInRect(mx, buttonY, b.rect)) {
            onButton(b.id);
            return;
        }
    }
    if (screen_ == Screen::Menu) return;
    if (screen_ == Screen::Settings) {
        handleSlider(mx, my);
        return;
    }
    if (screen_ == Screen::Playing) handleBoardClick(mx, my);
}

void App::drawBackground() {
    if (screen_ == Screen::Menu) {
        const float W = float(std::max(1, logicalWidth()));
        const float H = float(std::max(1, logicalHeight()));
        drawGradientRect(0, 0, W, H,
                         SDL_Color{13, 24, 44, 255}, SDL_Color{3, 6, 13, 255});

        // Soft halo behind the original splash, then a sparse star field so
        // the launcher feels alive without competing with the artwork.
        SDL_SetRenderDrawColor(renderer_, 44, 116, 196, 10);
        SDL_FRect halo{W * 0.135f, H * 0.061f, W * 0.729f, H * 0.584f};
        SDL_RenderFillRect(renderer_, &halo);
        SDL_SetRenderDrawColor(renderer_, 72, 150, 230, 7);
        SDL_FRect halo2{W * 0.166f, H * 0.086f, W * 0.668f, H * 0.535f};
        SDL_RenderFillRect(renderer_, &halo2);

        const int iw = std::max(1, int(W));
        const int ih = std::max(1, int(H) - MENU_BAR_H - 16);
        for (int i = 0; i < 72; ++i) {
            const float sx = float((i * 97 + 31) % iw);
            const float sy = float(MENU_BAR_H + 8 + (i * 53) % ih);
            const float tw = 0.45f + 0.55f * std::sin(animTime_ * 0.9f + float(i) * 1.7f);
            const Uint8 a = Uint8(18 + 42 * std::max(0.0f, tw));
            SDL_SetRenderDrawColor(renderer_, 170, 205, 245, a);
            SDL_FRect dot{sx, sy, (i % 7 == 0) ? 2.0f : 1.0f,
                          (i % 7 == 0) ? 2.0f : 1.0f};
            SDL_RenderFillRect(renderer_, &dot);
        }
        return;
    }
    if (screen_ == Screen::Settings || screen_ == Screen::Highscores ||
        screen_ == Screen::Statistics || screen_ == Screen::Help) {
        drawGradientRect(0, 0, float(logicalWidth()), float(logicalHeight()),
                         SDL_Color{12, 21, 40, 255}, SDL_Color{3, 6, 13, 255});
        return;
    }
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
    SDL_FRect shadow{x + 4, y + 4, w, h};
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 90);
    SDL_RenderFillRect(renderer_, &shadow);
    drawGradientRect(x, y, w, h,
                     SDL_Color{20, 31, 49, 248}, SDL_Color{7, 12, 21, 248});
    SDL_FRect r{x, y, w, h};
    SDL_SetRenderDrawColor(renderer_, 70, 110, 160, 220);
    SDL_RenderRect(renderer_, &r);
    SDL_FRect inner{x + 2, y + 2, w - 4, h - 4};
    SDL_SetRenderDrawColor(renderer_, 30, 42, 58, 160);
    SDL_RenderRect(renderer_, &inner);
    SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 26);
    SDL_RenderLine(renderer_, x + 2, y + 2, x + w - 2, y + 2);
}

void App::drawGradientRect(float x, float y, float w, float h,
                           SDL_Color top, SDL_Color bottom) {
    auto f = [](SDL_Color c) {
        return SDL_FColor{float(c.r) / 255.0f, float(c.g) / 255.0f,
                          float(c.b) / 255.0f, float(c.a) / 255.0f};
    };
    SDL_Vertex v[4] = {};
    v[0].position = SDL_FPoint{x, y};
    v[0].color = f(top);
    v[1].position = SDL_FPoint{x + w, y};
    v[1].color = f(top);
    v[2].position = SDL_FPoint{x + w, y + h};
    v[2].color = f(bottom);
    v[3].position = SDL_FPoint{x, y + h};
    v[3].color = f(bottom);
    const int indices[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(renderer_, nullptr, v, 4, indices, 6);
}

void App::drawMenuOrb(const char* sprite, float x, float y, float size, Uint8 alpha) {
    Sprite s = assets_.sprite(sprite);
    if (!s.valid) return;
    SDL_Texture* tex = assets_.textureFor(s);
    if (!tex) return;
    SDL_SetTextureAlphaMod(tex, alpha);
    SDL_FRect dst{x, y, size, size};
    SDL_RenderTexture(renderer_, tex, &s.src, &dst);
    SDL_SetTextureAlphaMod(tex, 255);
}

TTF_Font* App::fontFor(int size) {
    const int px = std::max(1, int(std::lround(float(size) * textScale_)));
    auto it = fonts_.find(px);
    if (it != fonts_.end()) return it->second;
    if (fontPath_.empty()) return nullptr;
    TTF_Font* f = TTF_OpenFont(fontPath_.c_str(), float(px));
    if (f) fonts_[px] = f;
    return f;
}

void App::drawText(const std::string& text, float x, float y, int size, SDL_Color color, int align) {
    if (text.empty() || fonts_.empty()) return;
    if (!fontFor(size)) return;

    SDL_Texture* tex = textTexture(text, size, color);
    if (!tex) return;
    // Text is rasterised at the UI scale, then drawn in logical units so the
    // renderer scale maps it back to native pixels 1:1.  Upscaling a small
    // texture with NEAREST is what made the old menu look pixelated.
    const float inv = 1.0f / textScale_;
    float tw = 0, th = 0;
    SDL_GetTextureSize(tex, &tw, &th);
    tw *= inv;
    th *= inv;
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
    TTF_Font* font = fontFor(size);
    if (!font) return 0;
    int w = 0, h = 0;
    TTF_GetStringSize(font, text.c_str(), text.size(), &w, &h);
    return float(w) / textScale_;
}

SDL_Texture* App::textTexture(const std::string& text, int size, SDL_Color color) {
    const int px = std::max(1, int(std::lround(float(size) * textScale_)));
    const std::string key = text + "#" + std::to_string(px) + "#" +
                            std::to_string(color.r) + "," + std::to_string(color.g) + "," +
                            std::to_string(color.b) + "," + std::to_string(color.a);
    auto it = textCache_.find(key);
    if (it != textCache_.end()) return it->second;

    TTF_Font* font = fontFor(size);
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

float App::bitmapHeight(const std::string& text, float scale) {
    if (!assets_.fontAtlas() || assets_.layout().fontChars.empty()) {
        return 18 * scale;
    }
    float h = 0;
    for (char c : text) {
        auto it = assets_.layout().fontChars.find(c);
        if (it != assets_.layout().fontChars.end()) h = std::max(h, it->second.h * scale);
    }
    return h > 0 ? h : 18 * scale;
}

// The original score/time digits are bright blue with a thick white outline.
// The font atlas is a white glyph mask, so the outline is the same glyph drawn
// at eight small offsets behind a blue fill.
void App::drawBitmapTextOutlined(const std::string& text, float x, float y, float scale,
                                 SDL_Color fill, SDL_Color outline) {
    const float o = std::max(1.0f, bitmapHeight(text, scale) / 45.0f);
    static const float offs[8][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1},
        {-1, -1}, {1, -1}, {-1, 1}, {1, 1},
    };
    for (const auto& d : offs) {
        drawBitmapText(text, x + d[0] * o, y + d[1] * o, scale, outline);
    }
    drawBitmapText(text, x, y, scale, fill);
}

void App::buildSpriteCache() {
    // Original colour order: 0 black, 1 blue, 2 red, 3 white, 4 yellow,
    // 5 green, 6 orange, 7 lblue, 8 purple.
    static const char* regular[9] = {
        "black", "blue", "red", "white", "yellow",
        "green", "orange", "lblue", "purple"
    };
    for (int i = 0; i < 9; ++i) sprites_.regular[i] = assets_.sprite(regular[i]);
    sprites_.twoColor[0] = assets_.sprite("twocolorbluewhite");
    sprites_.twoColor[1] = assets_.sprite("twocolorredorange");
    sprites_.twoColor[2] = assets_.sprite("twocolorgreenyellow");
    sprites_.multiplier[0] = assets_.sprite("3x");
    sprites_.multiplier[1] = assets_.sprite("6x");
    sprites_.multiplier[2] = assets_.sprite("9x");
    // The engine advances bitmap animations at ~45.6 ms/step; five propeller
    // frames cover 0.228 s and the explosion uses fourteen frames.
    for (int i = 0; i < 5; ++i) sprites_.propeller[i] = assets_.sprite("propeller" + std::to_string(i));
    for (int i = 0; i < 14; ++i) sprites_.explosion[i] = assets_.sprite("explosion" + std::to_string(i));
    sprites_.joker = assets_.sprite("joker");
    sprites_.dynamite = assets_.sprite("dynamite");
    sprites_.paintBucket = assets_.sprite("eimer");
    sprites_.hourglass = assets_.sprite("hourglass");
    sprites_.magnet = assets_.sprite("magnet");
    sprites_.empty = assets_.sprite("empty");
    sprites_.title = assets_.sprite("title0");
}

const Sprite* App::pieceSprite(const Piece& p) const {
    switch (p.kind) {
    case PieceKind::Regular:
        return &sprites_.regular[std::clamp(p.color, 0, 8)];
    case PieceKind::TwoColor:
        if (p.color == 1 && p.color2 == 3) return &sprites_.twoColor[0];
        if (p.color == 5 && p.color2 == 4) return &sprites_.twoColor[2];
        return &sprites_.twoColor[1];
    case PieceKind::Joker: return &sprites_.joker;
    case PieceKind::Dynamite: return &sprites_.dynamite;
    case PieceKind::PaintBucket: return &sprites_.paintBucket;
    case PieceKind::Multiplier:
        if (p.mult == 3) return &sprites_.multiplier[0];
        if (p.mult == 6) return &sprites_.multiplier[1];
        return &sprites_.multiplier[2];
    case PieceKind::Hourglass: return &sprites_.hourglass;
    case PieceKind::Magnet: return &sprites_.magnet;
    case PieceKind::Propeller: {
        const int frame = reducedMotion_ ? 0 : int(animTime_ / 0.0456f) % 5;
        return &sprites_.propeller[frame];
    }
    default: return nullptr;
    }
}

void App::drawPiece(const Piece& p, float x, float y, float scale) {
    if (p.empty()) return;
    const Sprite* s = pieceSprite(p);
    if (!s || !s->valid) {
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
    SDL_RenderTexture(renderer_, assets_.textureFor(*s), &s->src, &dst);

    if (colorblind_ && (p.kind == PieceKind::Regular || p.kind == PieceKind::TwoColor)) {
        static const char* letters[9] = {"K", "B", "R", "W", "Y", "G", "O", "L", "P"};
        std::string letter = p.kind == PieceKind::TwoColor ? "2" : letters[std::clamp(p.color, 0, 8)];
        drawTextShadow(letter, x + cell * 0.5f, y + cell * 0.22f, 14, SDL_Color{255, 255, 255, 255}, 1);
    }
}

void App::drawDissolveSparkle(float cx, float cy, float u) {
    SDL_Texture* tex = assets_.glitzernTexture();
    if (!tex) return;
    const AlsLayout& L = assets_.layout();
    const Texture& gt = assets_.glitzernTextureSize();

    // .als set3_sfx0part1/part2: glitzern2 starts at 23.1% and grows to 100%
    // over 12 steps, then shrinks back to 23.1% while rotating 0->83->166°.
    float scale = 1.0f;
    float rot = 0.0f;
    if (u < 0.5f) {
        const float v = u / 0.5f;
        scale = 0.231f + 0.769f * v;
        rot = 83.0f * v;
    } else {
        const float v = (u - 0.5f) / 0.5f;
        scale = 1.0f - 0.769f * v;
        rot = 83.0f + 83.0f * v;
    }
    const float alpha = u < 0.9f ? 1.0f : std::clamp((1.0f - u) / 0.1f, 0.0f, 1.0f);

    // The sparkle sits at the lower-right edge of the score digit.
    cx += float(L.cell) * 0.16f;
    cy += float(L.cell) * 0.16f;

    const float w = float(L.cell) * 0.625f * scale;
    const float h = w * float(std::max(1, gt.h)) / float(std::max(1, gt.w));
    SDL_FRect dst{cx - w * 0.5f, cy - h * 0.5f, w, h};
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_ADD);
    SDL_SetTextureAlphaMod(tex, Uint8(alpha * 255.0f));
    SDL_RenderTextureRotated(renderer_, tex, nullptr, &dst, rot, nullptr, SDL_FLIP_NONE);
    SDL_SetTextureAlphaMod(tex, 255);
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

    // Accumulate every mark on a transparent layer with opaque colours, then
    // composite the layer once.  Drawing each translucent segment straight
    // onto the board made the alpha stack up at every corner and produced the
    // dark patches at the joints.
    auto drawMarks = [&](bool opaque) {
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
                const bool core = off == 0;
                const Uint8 alpha = opaque ? 255
                                           : (core ? baseAlpha : Uint8(baseAlpha * 0.30f));
                if (core) SDL_SetRenderDrawColor(renderer_, 110, 205, 255, alpha);
                else SDL_SetRenderDrawColor(renderer_, 70, 145, 205, alpha);
                SDL_RenderLine(renderer_, a.x + nx * off, a.y + ny * off,
                               b.x + nx * off, b.y + ny * off);
            }
        }

        for (size_t i = 1; i + 1 < path.size(); ++i) {
            const SDL_FPoint p = center(path[i]);
            const float d = 2.5f * u;
            SDL_FRect dot{p.x - d, p.y - d, d * 2, d * 2};
            SDL_SetRenderDrawColor(renderer_, 190, 235, 255,
                                   opaque ? 255 : Uint8(225 * pulse));
            SDL_RenderFillRect(renderer_, &dot);
        }

        const SDL_FPoint dst = center(path.back());
        for (int r = 7; r <= 11; r += 4) {
            const float rr = float(r) * u;
            SDL_FRect ring{dst.x - rr, dst.y - rr, rr * 2, rr * 2};
            SDL_SetRenderDrawColor(renderer_, 165, 225, 255,
                                   opaque ? 255 : Uint8(190 * pulse));
            SDL_RenderRect(renderer_, &ring);
        }
    };

    SDL_Texture* previousTarget = SDL_GetRenderTarget(renderer_);
    ensurePathLayer(viewW_, viewH_);
    if (pathLayer_) {
        SDL_SetRenderTarget(renderer_, pathLayer_);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 0);
        SDL_RenderClear(renderer_);
        drawMarks(true);
        SDL_SetRenderTarget(renderer_, previousTarget);
        SDL_SetTextureAlphaMod(pathLayer_, baseAlpha);
        SDL_RenderTexture(renderer_, pathLayer_, nullptr, nullptr);
        SDL_SetTextureAlphaMod(pathLayer_, 255);
    } else {
        drawMarks(false);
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
                // .als plopping_up: 16 steps, scale 0.10 -> 1.00, measured at
                // ~0.73 s in the live oracle (new balls start tiny and grow).
                const float t = std::min(1.0f, s.t / 0.73f);
                scale = 0.10f + 0.90f * t;
                break;
            }
        }
    }
    drawPiece(p, px, py, scale);
}

void App::drawHud() {
    const AlsLayout& L = assets_.layout();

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
        // not text.  The .als already stores per-set sprite rectangles at the
        // right native size (set2 is ~0.72x set3, set1 ~0.45x), so these are
        // blitted 1:1 over the scaled background.  Scaling them again by
        // backgroundW/1273 made every set1/set2 caption and button too small.
        auto drawCaption = [&](const char* name, int x, int y) {
            Sprite s = assets_.sprite(name);
            if (!s.valid || !assets_.sheet()) return;
            SDL_FRect dst{float(x), float(y), s.src.w, s.src.h};
            SDL_RenderTexture(renderer_, assets_.sheet(), &s.src, &dst);
        };
        // The "2000" caption variants belong to the separate 2000 edition,
        // not to a score threshold. Use the standard captions for 1.81.
        drawCaption("scorecaption0", L.scoreCaptionX, L.scoreCaptionY);
        drawCaption("previewcaption0", L.previewCaptionX, L.previewCaptionY);
        if (game_.timeBased()) {
            drawCaption("timecaption0", L.timeCaptionX, L.timeCaptionY);
        }
        // 1.81 has no visible undo HUD: the .als still carries undocaption/
        // undobewell coordinates, but no such bitmap exists and the binary has
        // no undocaption string or xref.  The keys are legacy data.
        drawCaption(sfxOn_ ? "soundbutton_enabled" : "soundbutton_disabled",
                    L.soundButtonX, L.soundButtonY);
        drawCaption(musicOn_ ? "musicbutton_enabled" : "musicbutton_disabled",
                    L.musicButtonX, L.musicButtonY);
    }

    // The original does not zero-pad the score: a three-point move shows "3",
    // not "000003" (verified against the live 1.81 oracle).
    char scoreBuf[32];
    std::snprintf(scoreBuf, sizeof(scoreBuf), "%d", game_.score());
    // The original renders the HUD digits at about 80% of the font atlas cell
    // (set3 glyph cell is 50px; the visible outlined digit is ~42px).
    const float scoreScale = 0.92f;
    // .als scorey is the vertical centre of the number, not its top edge
    // (original "3" spans y=290..330 around scorey=310 at big size).
    drawBitmapTextOutlined(scoreBuf, float(L.scoreX) - bitmapWidth(scoreBuf, scoreScale) * 0.5f,
                           float(L.scoreY) - bitmapHeight(scoreBuf, scoreScale) * 0.5f,
                           scoreScale, SDL_Color{30, 120, 245, 255},
                           SDL_Color{255, 255, 255, 255});

    if (comboDisplay_ > 1) {
        const float t = std::clamp(comboIn_, 0.0f, 1.0f);
        const float c1 = 1.70158f;
        const float c3 = c1 + 1.0f;
        const float u = t - 1.0f;
        const float ease = 1.0f + c3 * u * u * u + c1 * u * u;
        const float out = 1.0f - comboOut_;
        const float scale = (0.55f + 0.45f * ease) * (0.85f + 0.15f * out);
        const float alpha = std::min(1.0f, t * 2.5f) * out;
        const std::string combo = "x" + std::to_string(comboDisplay_);
        const float w = bitmapWidth(combo, scale);
        const float x = float(L.scoreX) - w * 0.5f;
        const float y = float(L.scoreY + 28) + (1.0f - ease) * 14.0f;
        const Uint8 a = Uint8(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
        drawBitmapText(combo, x + 2.0f, y + 2.0f, scale, SDL_Color{0, 0, 0, Uint8(a * 3 / 5)});
        drawBitmapText(combo, x, y, scale, SDL_Color{255, 225, 120, a});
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
                          bw.src.w, bw.src.h};
            SDL_RenderTexture(renderer_, assets_.sheet(), &bw.src, &dst);
        }
        const int t = std::max(0, game_.timeLeft());
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d:%02d", t / 60, t % 60);
        const SDL_Color c = t <= 10 ? SDL_Color{235, 60, 50, 255} : SDL_Color{30, 120, 245, 255};
        drawBitmapTextOutlined(buf, float(L.timeX) - bitmapWidth(buf, 0.92f) * 0.5f,
                               float(L.timeY) - bitmapHeight(buf, 0.92f) * 0.5f,
                               0.92f, c, SDL_Color{255, 255, 255, 255});
    }

    // Preview column.  The preview *is* the factory queue: its length is the
    // number of balls that will be injected on the next clean move.  The
    // original draws the whole queue, capped by the skin's max_preview_size
    // (8 in all shipped skins).  There is no +1 lookahead.
    const auto& preview = game_.preview();
    const int shownPreview = std::min(int(preview.size()), L.maxPreview);
    for (int i = 0; i < shownPreview; ++i) {
        // Both .als previewx and previewy are the centre of the first ball,
        // not its top-left corner.  The original centres are 195, 286, 377, …
        // at big size; drawing at previewY put every ball 40px too low.
        const float px = float(L.previewX - L.cell / 2);
        const float py = float(L.previewY - L.cell / 2 + i * (L.cell + L.previewGap));
        drawPiece(preview[i], px, py, 1.0f);
    }
}

void App::drawGame() {
    const AlsLayout& L = assets_.layout();

    // Empty cells / board grid. The original empty-cell sprite is opaque and
    // covers the layout sheet that the background texture contains.
    const Sprite& empty = sprites_.empty;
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
            bool blown = false;
            for (const PropellerPush& b : game_.propellerPushes()) {
                if (b.toX == x && b.toY == y) { blown = true; break; }
            }
            if (blown) continue;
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

    // Balls blown by a fan slide to the far end of their line.  The board
    // already contains the destination piece, so it is skipped above and drawn
    // here at the interpolated position.
    for (const PropellerPush& b : game_.propellerPushes()) {
        const float u = std::clamp(b.t / std::max(0.001f, b.duration), 0.0f, 1.0f);
        // TMovingMotor moves at constant speed; the oracle's ball move is
        // 0.10 s/cell, so the propeller push uses the same linear ramp.
        const float e = u;
        const float cx = float(b.fromX) + float(b.toX - b.fromX) * e;
        const float cy = float(b.fromY) + float(b.toY - b.fromY) * e;
        drawPiece(b.piece, float(L.boardX) + cx * L.cell,
                  float(L.boardY) + cy * L.cell, 1.0f);
    }

    // Normal-ball dissolve: the oracle capture shows only the ball shrinking.
    // The glitzern2 sparkle belongs to the score popup below, not to each
    // dissolved ball.
    for (const Dissolve& d : game_.dissolves()) {
        const float u = std::clamp(d.t / 0.73f, 0.0f, 1.0f);
        const float px = float(L.boardX + d.x * L.cell);
        const float py = float(L.boardY + d.y * L.cell);
        drawPiece(d.piece, px, py, 1.0f - u);
    }

    // Score gained by the move, shown over the destination ball exactly like
    // the original: a native-size blue/white bitmap digit with the additive
    // glitzern2 sparkle growing and rotating at its lower-right edge.
    for (const ScorePopup& p : game_.scorePopups()) {
        const float u = std::clamp(p.t / 1.10f, 0.0f, 1.0f);
        const float alpha = u < 0.90f ? 1.0f : std::clamp((1.0f - u) / 0.10f, 0.0f, 1.0f);
        const std::string text = std::to_string(p.points);
        const float scale = 1.0f; // font atlas is already the right size
        const float w = bitmapWidth(text, scale);
        const float h = bitmapHeight(text, scale);
        const float cx = float(L.boardX + p.x * L.cell) + L.cell * 0.5f;
        const float cy = float(L.boardY + p.y * L.cell) + L.cell * 0.5f;
        drawBitmapTextOutlined(text, cx - w * 0.5f, cy - h * 0.5f, scale,
                               SDL_Color{30, 120, 245, Uint8(alpha * 255.0f)},
                               SDL_Color{255, 255, 255, Uint8(alpha * 255.0f)});
        drawDissolveSparkle(cx, cy, u);
    }

    // Explosions.
    if (!game_.explosions().empty()) {
        SDL_SetTextureBlendMode(assets_.ballAtlas(), SDL_BLENDMODE_ADD);
        for (const Explosion& e : game_.explosions()) {
            const int frame = std::clamp(int(e.t / 0.64f * 14.0f), 0, 13);
            const Sprite& s = sprites_.explosion[frame];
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
    const Sprite& title = sprites_.title;
    if (title.valid && assets_.titleTexture()) {
        SDL_FRect dst{float(L.titleX), float(L.titleY), title.src.w, title.src.h};
        SDL_RenderTexture(renderer_, assets_.titleTexture(), &title.src, &dst);
    } else if (!assets_.hasOriginalArt()) {
        drawTextShadow("ARCADE LINES", 10, 10, 24, SDL_Color{235, 245, 255, 255});
    }
}

void App::layoutMenuBar() {
    menuTopRects_.clear();
    const auto& model = mainMenuModel(inGameMenuScreen(screen_));
    float x = 8.0f;
    for (const MenuEntry& e : model) {
        const float w = textWidth(menuDisplayLabel(e.label), MENU_FONT) + MENU_SIDE_PAD * 2.0f;
        menuTopRects_.push_back(SDL_FRect{x, 0, w, float(MENU_BAR_H)});
        x += w;
    }
}

MenuLayout App::buildMenuLayout() {
    MenuLayout out;
    if (menuPath_.empty()) return out;
    layoutMenuBar();
    if (menuTopRects_.empty()) return out;

    const int vw = logicalWidth();
    const int vh = logicalHeight();
    const int top = std::clamp(menuPath_[0], 0, int(menuTopRects_.size()) - 1);
    const auto& model = mainMenuModel(inGameMenuScreen(screen_));
    const std::vector<MenuEntry>* items = &model[top].children;
    std::vector<int> prefix = {top};
    float x = menuTopRects_[top].x;
    float y = float(MENU_BAR_H);

    for (int depth = 0;; ++depth) {
        float w = 150.0f;
        for (const MenuEntry& e : *items) {
            if (e.label == "-") continue;
            float iw = textWidth(menuDisplayLabel(e.label), MENU_FONT) + 58.0f;
            const std::string shortcut = menuShortcut(e.label);
            if (!shortcut.empty()) iw += textWidth(shortcut, MENU_FONT) + 26.0f;
            if (!e.children.empty()) iw += 20.0f;
            w = std::max(w, iw);
        }
        const float h = float(items->size()) * MENU_ROW_H + 8.0f;
        if (x + w > float(vw) - 2.0f) x = std::max(2.0f, float(vw) - w - 2.0f);
        if (y + h > float(vh) - 2.0f) y = std::max(float(MENU_BAR_H), float(vh) - h - 2.0f);
        out.panels.push_back(SDL_FRect{x, y, w, h});

        for (int i = 0; i < int(items->size()); ++i) {
            MenuHit hit;
            hit.rect = SDL_FRect{x + 4.0f, y + 4.0f + float(i) * MENU_ROW_H,
                                 w - 8.0f, MENU_ROW_H};
            hit.path = prefix;
            hit.path.push_back(i);
            hit.entry = &(*items)[i];
            hit.depth = depth;
            out.hits.push_back(hit);
        }

        if (depth + 1 >= int(menuPath_.size())) break;
        const int sel = menuPath_[depth + 1];
        if (sel < 0 || sel >= int(items->size())) break;
        const MenuEntry& parent = (*items)[sel];
        if (parent.children.empty()) break;

        SDL_FRect parentRect{};
        for (const MenuHit& hit : out.hits) {
            if (hit.depth == depth && hit.path.back() == sel) { parentRect = hit.rect; break; }
        }
        x = x + w - 4.0f;
        y = parentRect.y - 2.0f;
        items = &parent.children;
        prefix.push_back(sel);
    }
    return out;
}

void App::drawMenuLabel(const std::string& label, float x, float y, int size, SDL_Color color) {
    // Accelerator markers are stripped; the modern toolbar does not paint the
    // old permanent Win95 underlines.
    drawText(menuDisplayLabel(label), x, y, size, color);
}

bool App::menuChecked(int id) const {
    if (id >= 1100 && id <= 1107) return selectedLevel_ == modeForMenuIndex(id - 1100);
    if (id == 1300) return assets_.layout().sizeSet == 1;
    if (id == 1301) return assets_.layout().sizeSet == 2;
    if (id == 1302) return assets_.layout().sizeSet == 3;
    if (id >= 1400 && id <= 1410) {
        const int p = id == 1410 ? 100 : (id - 1400) * 10;
        if (p == 0) return !musicOn_ || musicVolume_ <= 0.001f;
        return musicOn_ && int(musicVolume_ * 100.0f + 0.5f) == p;
    }
    if (id >= 1500 && id <= 1510) {
        const int p = id == 1510 ? 100 : (id - 1500) * 10;
        if (p == 0) return !sfxOn_ || sfxVolume_ <= 0.001f;
        return sfxOn_ && int(sfxVolume_ * 100.0f + 0.5f) == p;
    }
    if (id == 1310) return true;
    return false;
}

bool App::menuBarVisible() const {
    // The ribbon is always available during play.  It lives above the game
    // canvas, so it never covers the board or the original title art.
    return screen_ == Screen::Menu || screen_ == Screen::Playing ||
           screen_ == Screen::Paused || screen_ == Screen::GameOver;
}

void App::drawMenuBar() {
    layoutMenuBar();
    const float vw = float(logicalWidth());

    // Modern flat ribbon: subtle vertical gradient, one accent for hover/open.
    drawGradientRect(0, 0, vw, float(MENU_BAR_H),
                     SDL_Color{20, 27, 40, 250}, SDL_Color{10, 14, 22, 250});
    SDL_SetRenderDrawColor(renderer_, 44, 58, 78, 255);
    SDL_RenderLine(renderer_, 0, 0, vw, 0);
    SDL_SetRenderDrawColor(renderer_, 58, 74, 98, 255);
    SDL_RenderLine(renderer_, 0, float(MENU_BAR_H) - 1.0f, vw, float(MENU_BAR_H) - 1.0f);

    const auto& model = mainMenuModel(inGameMenuScreen(screen_));
    for (int i = 0; i < int(model.size()) && i < int(menuTopRects_.size()); ++i) {
        const SDL_FRect& r = menuTopRects_[i];
        const bool open = !menuPath_.empty() && menuPath_[0] == i;
        const bool hover = pointInRect(mouseX_, mouseY_, r);
        if (open || hover) {
            SDL_FRect hl{r.x + 2.0f, 4.0f, r.w - 4.0f, float(MENU_BAR_H) - 8.0f};
            SDL_SetRenderDrawColor(renderer_, 43, 84, 145, 255);
            SDL_RenderFillRect(renderer_, &hl);
            SDL_SetRenderDrawColor(renderer_, 90, 150, 225, 255);
            SDL_RenderLine(renderer_, hl.x + 2.0f, hl.y + hl.h - 1.0f,
                           hl.x + hl.w - 2.0f, hl.y + hl.h - 1.0f);
        }
        drawMenuLabel(model[i].label, r.x + MENU_SIDE_PAD, 13.0f, MENU_FONT,
                      (open || hover) ? SDL_Color{255, 255, 255, 255}
                                      : SDL_Color{206, 215, 228, 255});
    }

    // Quiet right-hand status: identity on the launcher, live mode/score in
    // game.  Skip it on the narrow set1 ribbon where it would collide.
    std::string right;
    if (screen_ == Screen::Menu) {
        right = "OPEN SOURCE PORT";
    } else if (vw >= 900.0f && !levels_.empty()) {
        right = levels_[selectedLevel_].name + "  ·  " +
                std::to_string(game_.score()) + " PTS";
    }
    if (!right.empty()) {
        drawText(right, vw - 14.0f, 14.0f, 10, SDL_Color{112, 134, 162, 255}, 2);
    }

    if (menuPath_.empty()) return;
    const MenuLayout layout = buildMenuLayout();
    for (const SDL_FRect& p : layout.panels) {
        SDL_FRect shadow{p.x + 3.0f, p.y + 4.0f, p.w, p.h};
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 120);
        SDL_RenderFillRect(renderer_, &shadow);
        SDL_SetRenderDrawColor(renderer_, 25, 29, 38, 252);
        SDL_RenderFillRect(renderer_, &p);
        SDL_SetRenderDrawColor(renderer_, 82, 98, 124, 255);
        SDL_RenderRect(renderer_, &p);
    }
    for (const MenuHit& hit : layout.hits) {
        const MenuEntry& e = *hit.entry;
        const SDL_FRect& r = hit.rect;
        if (e.label == "-") {
            SDL_SetRenderDrawColor(renderer_, 58, 68, 84, 255);
            SDL_RenderLine(renderer_, r.x + 8.0f, r.y + MENU_ROW_H * 0.5f,
                           r.x + r.w - 8.0f, r.y + MENU_ROW_H * 0.5f);
            continue;
        }
        const bool hover = pointInRect(mouseX_, mouseY_, r) && e.enabled;
        if (hover) {
            SDL_SetRenderDrawColor(renderer_, 43, 84, 145, 255);
            SDL_RenderFillRect(renderer_, &r);
        }
        const SDL_Color textColor = !e.enabled ? SDL_Color{108, 116, 130, 255}
                                  : hover ? SDL_Color{255, 255, 255, 255}
                                          : SDL_Color{214, 222, 234, 255};
        if (menuChecked(e.id)) {
            const float cx = r.x + 10.0f;
            const float cy = r.y + MENU_ROW_H * 0.5f;
            SDL_SetRenderDrawColor(renderer_, hover ? 255 : 120,
                                   hover ? 255 : 180, 255, 255);
            SDL_RenderLine(renderer_, cx, cy, cx + 3.0f, cy + 4.0f);
            SDL_RenderLine(renderer_, cx + 3.0f, cy + 4.0f, cx + 9.0f, cy - 4.0f);
        }
        drawMenuLabel(e.label, r.x + 26.0f, r.y + 5.0f, MENU_FONT, textColor);
        if (!e.children.empty()) {
            SDL_SetRenderDrawColor(renderer_, textColor.r, textColor.g, textColor.b, 255);
            const float ax = r.x + r.w - 15.0f;
            const float ay = r.y + MENU_ROW_H * 0.5f - 4.0f;
            SDL_RenderLine(renderer_, ax, ay, ax + 5.0f, ay + 4.0f);
            SDL_RenderLine(renderer_, ax + 5.0f, ay + 4.0f, ax, ay + 8.0f);
        } else {
            const std::string shortcut = menuShortcut(e.label);
            if (!shortcut.empty()) {
                drawText(shortcut, r.x + r.w - 12.0f, r.y + 5.0f, MENU_FONT,
                         hover ? SDL_Color{225, 235, 250, 255}
                               : SDL_Color{132, 144, 164, 255}, 2);
            }
        }
    }
}

MenuRects App::menuRects() const {
    MenuRects r;
    const float W = float(std::max(1, logicalWidth()));
    const float H = float(std::max(1, logicalHeight()));
    const Texture& splash = assets_.splashTexture();
    const float aspect = (splash.w > 0 && splash.h > 0)
                             ? float(splash.h) / float(splash.w)
                             : 240.0f / 400.0f;

    const bool wide = W > H * 1.45f;
    if (wide) {
        // Splash on the left, actions on the right.  This is the natural
        // composition for a 16:9 or ultrawide window.
        const float leftX = W * 0.04f;
        const float leftW = W * 0.50f;
        const float rightX = W * 0.58f;
        const float rightW = W * 0.36f;

        float sh = std::min(H * 0.70f, leftW * aspect);
        float sw = sh / aspect;
        if (sw > leftW) { sw = leftW; sh = sw * aspect; }
        r.splash = {leftX + (leftW - sw) * 0.5f, (H - sh) * 0.5f, sw, sh};

        const float ph = H * 0.11f;
        r.primary = {rightX, H * 0.20f, rightW, ph};
        const float bh = H * 0.072f;
        const float gap = H * 0.012f;
        float y = r.primary.y + ph + H * 0.04f;
        for (int i = 0; i < 5; ++i) {
            r.secondary[i] = {rightX, y, rightW, bh};
            y += bh + gap;
        }
        r.modePanel = {rightX, std::min(H * 0.82f, y + H * 0.02f), rightW, H * 0.10f};

        const float orb = std::min(W, H) * 0.10f;
        r.orbs[0] = {W * 0.02f, H * 0.12f, orb, orb};
        r.orbs[1] = {W * 0.05f, H * 0.72f, orb, orb};
        r.orbs[2] = {W * 0.92f, H * 0.12f, orb, orb};
        r.orbs[3] = {W * 0.90f, H * 0.72f, orb, orb};
    } else {
        // Narrow/4:3 windows keep the original vertical composition.
        const float contentW = W * 0.64f;
        const float x = (W - contentW) * 0.5f;

        float sh = std::min(H * 0.40f, contentW * aspect);
        float sw = sh / aspect;
        if (sw > contentW) { sw = contentW; sh = sw * aspect; }
        r.splash = {(W - sw) * 0.5f, H * 0.10f, sw, sh};

        const float ph = H * 0.105f;
        r.primary = {x, r.splash.y + sh + H * 0.04f, contentW, ph};
        const float bh = H * 0.072f;
        const float gap = contentW * 0.012f;
        const float bw = (contentW - gap * 4.0f) / 5.0f;
        float bx = x;
        for (int i = 0; i < 5; ++i) {
            r.secondary[i] = {bx, r.primary.y + ph + H * 0.03f, bw, bh};
            bx += bw + gap;
        }
        r.modePanel = {x, r.secondary[0].y + bh + H * 0.03f, contentW, H * 0.095f};

        const float orb = std::min(W, H) * 0.10f;
        r.orbs[0] = {W * 0.04f, H * 0.17f, orb, orb};
        r.orbs[1] = {W * 0.07f, H * 0.62f, orb, orb};
        r.orbs[2] = {W * 0.88f, H * 0.17f, orb, orb};
        r.orbs[3] = {W * 0.86f, H * 0.62f, orb, orb};
    }

    r.glow = {r.primary.x - W * 0.01f, r.primary.y - H * 0.015f,
              r.primary.w + W * 0.02f, r.primary.h + H * 0.03f};
    const float arrow = std::min(r.modePanel.h * 0.62f, W * 0.045f);
    r.prev = {r.modePanel.x + r.modePanel.w * 0.02f,
              r.modePanel.y + (r.modePanel.h - arrow) * 0.5f, arrow, arrow};
    r.next = {r.modePanel.x + r.modePanel.w - arrow - r.modePanel.w * 0.02f,
              r.modePanel.y + (r.modePanel.h - arrow) * 0.5f, arrow, arrow};
    r.modeHit = {r.prev.x + arrow + 4.0f, r.modePanel.y + 4.0f,
                 std::max(1.0f, r.next.x - (r.prev.x + arrow) - 8.0f),
                 std::max(1.0f, r.modePanel.h - 8.0f)};
    return r;
}

void App::drawMenu() {
    const MenuRects r = menuRects();
    const float W = float(logicalWidth());
    const float H = float(logicalHeight());
    const float t = animTime_;

    // A few slow, low-alpha balls frame the original splash.  They are drawn
    // before the splash so the artwork always stays the focal point.
    static const char* orbNames[4] = {"red", "green", "blue", "yellow"};
    for (int i = 0; i < 4; ++i) {
        const float wob = r.orbs[i].w * 0.12f;
        drawMenuOrb(orbNames[i],
                    r.orbs[i].x + std::sin(t * (0.19f + i * 0.04f)) * wob,
                    r.orbs[i].y + std::cos(t * (0.24f + i * 0.03f)) * wob,
                    r.orbs[i].w, i < 2 ? 95 : 85);
    }

    if (assets_.splash()) {
        const float shadow = std::max(2.0f, H * 0.010f);
        SDL_FRect sh{r.splash.x + shadow, r.splash.y + shadow, r.splash.w, r.splash.h};
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 110);
        SDL_RenderFillRect(renderer_, &sh);
        SDL_RenderTexture(renderer_, assets_.splash(), nullptr, &r.splash);
        SDL_SetRenderDrawColor(renderer_, 92, 150, 220, 90);
        SDL_RenderRect(renderer_, &r.splash);
    } else {
        drawTextShadow("ARCADE LINES", W * 0.5f, r.splash.y + r.splash.h * 0.35f,
                       std::max(24, int(H * 0.098f)),
                       SDL_Color{235, 245, 255, 255}, 1);
        drawText("Open Source Port", W * 0.5f, r.splash.y + r.splash.h * 0.60f,
                 std::max(12, int(H * 0.041f)), SDL_Color{150, 200, 240, 255}, 1);
    }

    SDL_SetRenderDrawColor(renderer_, 48, 130, 220, 18);
    SDL_RenderFillRect(renderer_, &r.glow);

    // Mode selector slab.  The arrow buttons and the invisible centre hit
    // target are created in buildUI(), then painted by drawButtons().
    drawGradientRect(r.modePanel.x, r.modePanel.y, r.modePanel.w, r.modePanel.h,
                     SDL_Color{22, 34, 52, 245}, SDL_Color{10, 17, 28, 245});
    SDL_SetRenderDrawColor(renderer_, 62, 88, 122, 255);
    SDL_RenderRect(renderer_, &r.modePanel);
    drawText("GAME MODE", r.modePanel.x + r.modePanel.w * 0.5f,
             r.modePanel.y + r.modePanel.h * 0.10f,
             std::max(8, int(H * 0.018f)), SDL_Color{122, 145, 172, 255}, 1);
    const std::string modeName = levels_.empty() ? "Regular"
                                                : levels_[selectedLevel_].name;
    drawText(modeName, r.modePanel.x + r.modePanel.w * 0.5f,
             r.modePanel.y + r.modePanel.h * 0.36f,
             std::max(11, int(H * 0.031f)), SDL_Color{232, 242, 255, 255}, 1);

    std::string status = statusMessage_;
    if (status.size() > 68) status = status.substr(0, 65) + "...";
    if (status.empty()) status = "Original 1.81 data loaded";
    const int small = std::max(8, int(H * 0.020f));
    drawText(status, W * 0.025f, H - H * 0.043f, small, SDL_Color{122, 145, 172, 235});
    drawText("v0.1  ·  Ctrl+Q Quit", W * 0.975f, H - H * 0.043f, small,
             SDL_Color{122, 145, 172, 235}, 2);
}

void App::drawStatistics() {
    const float W = float(logicalWidth());
    const float H = float(logicalHeight());
    SDL_SetRenderDrawColor(renderer_, 4, 8, 15, 170);
    SDL_FRect overlay{0, 0, W, H};
    SDL_RenderFillRect(renderer_, &overlay);
    drawPanel(W * 0.06f, H * 0.06f, W * 0.88f, H * 0.86f);
    drawTextShadow("GAME STATISTICS", W * 0.5f, H * 0.07f,
                   std::max(16, int(H * 0.055f)), SDL_Color{235, 245, 255, 255}, 1);
    const int size = std::max(10, int(H * 0.026f));
    const float lx = W * 0.12f;
    const float vx = W * 0.58f;
    float y = H * 0.18f;
    const float step = H * 0.055f;
    auto row = [&](const char* label, const std::string& value) {
        drawText(label, lx, y, size, SDL_Color{215, 225, 240, 255});
        drawText(value, vx, y, size, SDL_Color{255, 225, 120, 255});
        y += step;
    };
    char buf[64];
    row("Highest-Scoring Move:", std::to_string(game_.highestMoveScore()));
    row("Longest Row Length:", std::to_string(game_.longestRow()));
    std::snprintf(buf, sizeof buf, "x%d", std::max(1, game_.bestCombo()));
    row("Biggest Combo Scored:", buf);
    const int rows = std::max(0, game_.totalRows());
    const int balls = std::max(0, game_.totalBalls());
    std::snprintf(buf, sizeof buf, "%.1f", rows > 0 ? double(balls) / rows : 0.0);
    row("Average Row Length:", buf);
    std::snprintf(buf, sizeof buf, "%.1f", rows > 0 ? double(game_.score()) / rows : 0.0);
    row("Average Points per Row:", buf);
    std::snprintf(buf, sizeof buf, "%.1f",
                  game_.moves() > 0 ? double(game_.score()) / game_.moves() : 0.0);
    row("Average Points Per Move:", buf);
    row("Total Moves Made:", std::to_string(game_.moves()));
    row("Total Rows Built:", std::to_string(rows));
    row("Total Balls Dissolved:", std::to_string(balls));
    row("Total Points Scored:", std::to_string(game_.score()));
}

void App::handleMenuMotion(float mx, float my) {
    layoutMenuBar();
    if (menuPath_.empty()) return;

    for (int i = 0; i < int(menuTopRects_.size()); ++i) {
        if (pointInRect(mx, my, menuTopRects_[i])) {
            if (menuPath_[0] != i) menuPath_ = {i};
            return;
        }
    }

    const MenuLayout layout = buildMenuLayout();
    for (const MenuHit& hit : layout.hits) {
        if (!pointInRect(mx, my, hit.rect)) continue;
        if (hit.entry->label == "-") return;
        if (hit.entry->children.empty()) {
            if (menuPath_.size() > hit.path.size()) menuPath_ = hit.path;
        } else {
            menuPath_ = hit.path;
            menuPath_.push_back(0);
        }
        return;
    }

    bool inside = false;
    for (const SDL_FRect& p : layout.panels) {
        if (pointInRect(mx, my, p)) { inside = true; break; }
    }
    if (!inside) closeMenus();
}

bool App::handleMenuClick(float mx, float my) {
    layoutMenuBar();
    const bool wasOpen = !menuPath_.empty();
    for (int i = 0; i < int(menuTopRects_.size()); ++i) {
        if (pointInRect(mx, my, menuTopRects_[i])) {
            if (menuPath_.size() == 1 && menuPath_[0] == i) closeMenus();
            else menuPath_ = {i};
            return true;
        }
    }
    if (menuPath_.empty()) return false;

    const MenuLayout layout = buildMenuLayout();
    for (const MenuHit& hit : layout.hits) {
        if (!pointInRect(mx, my, hit.rect)) continue;
        if (hit.entry->label == "-" || !hit.entry->enabled) return true;
        if (!hit.entry->children.empty()) {
            menuPath_ = hit.path;
            menuPath_.push_back(0);
            return true;
        }
        const int id = hit.entry->id;
        closeMenus();
        activateMenu(id);
        return true;
    }
    closeMenus();
    // A click outside an open menu dismisses it; consume the click so it does
    // not also select a board piece or press a button underneath.
    return wasOpen;
}

void App::closeMenus() {
    menuPath_.clear();
}

void App::activateMenu(int id) {
    auto returnTo = [&]() {
        return (screen_ == Screen::Playing || screen_ == Screen::Paused ||
                screen_ == Screen::GameOver) ? screen_ : Screen::Menu;
    };
    if (id == 1000) {
        startGame(selectedLevel_);
        return;
    }
    if (id == 1012) {
        if (screen_ == Screen::Playing) screen_ = Screen::Paused;
        else if (screen_ == Screen::Paused) screen_ = Screen::Playing;
        applyWindowSize();
        return;
    }
    if (id == 1013) {
        selectedX_ = selectedY_ = -1;
        screen_ = Screen::Menu;
        applyWindowSize();
        return;
    }
    if (id == 1001) {
        returnScreen_ = returnTo();
        highscoreMode_ = levels_.empty() ? 2 : levels_[selectedLevel_].handle;
        highscoreNotice_.clear();
        screen_ = Screen::Highscores;
        applyWindowSize();
        return;
    }
    if (id == 1002) {
        highscores_.clear();
        saveHighscores();
        statusMessage_ = "Highscores reset.";
        return;
    }
    if (id == 1003) {
        returnScreen_ = returnTo();
        screen_ = Screen::Statistics;
        applyWindowSize();
        return;
    }
    if (id == 1006) {
        running_ = false;
        return;
    }
    if (id >= 1100 && id <= 1107) {
        selectedLevel_ = modeForMenuIndex(id - 1100);
        statusMessage_ = "Game Mode: " + levels_[selectedLevel_].name;
        return;
    }
    if (id >= 1300 && id <= 1302) {
        setGraphicsSize(id - 1299);
        return;
    }
    if (id == 1310) {
        statusMessage_ = "Blue Star style is active.";
        return;
    }
    if (id == 1320) {
        settingsReturn_ = returnTo();
        screen_ = Screen::Settings;
        applyWindowSize();
        return;
    }
    if (id >= 1400 && id <= 1410) {
        const int p = id == 1410 ? 100 : (id - 1400) * 10;
        musicVolume_ = float(p) / 100.0f;
        musicOn_ = p > 0;
        applySettings();
        saveSettings();
        return;
    }
    if (id >= 1500 && id <= 1510) {
        const int p = id == 1510 ? 100 : (id - 1500) * 10;
        sfxVolume_ = float(p) / 100.0f;
        sfxOn_ = p > 0;
        applySettings();
        saveSettings();
        return;
    }
    if (id >= 1600 && id <= 1603) {
        helpPage_ = id - 1600;
        returnScreen_ = returnTo();
        screen_ = Screen::Help;
        applyWindowSize();
        return;
    }
}

void App::drawPaused() {
    SDL_SetRenderDrawColor(renderer_, 4, 6, 10, 185);
    SDL_FRect overlay{0, 0, float(viewW_), float(viewH_)};
    SDL_RenderFillRect(renderer_, &overlay);

    const float k = float(viewH_) / 890.0f;
    const float cx = float(viewW_) * 0.5f;
    const float cy = float(viewH_) * 0.42f;
    drawTextShadow("PAUSED", cx, cy - 54.0f * k,
                   std::max(16, int(40.0f * k)), SDL_Color{235, 245, 255, 255}, 1);
    drawText("Score " + std::to_string(game_.score()), cx, cy + 6.0f * k,
             std::max(11, int(20.0f * k)), SDL_Color{255, 225, 120, 255}, 1);
    drawText("Esc resumes  ·  use the menu for options", cx, cy + 44.0f * k,
             std::max(8, int(14.0f * k)), SDL_Color{180, 195, 215, 235}, 1);
}

GameOverRects App::gameOverRects() const {
    // Reference layout is the original VCL client area (333x268).  The set3
    // canvas is 1273x890, so dividing by that reference gives an exact
    // one-to-one dialog on set3 and a proportional one on set1/set2.  The 0.7
    // floor keeps the labels and buttons legible on the 578x404 skin.
    const int W = assets_.layout().backgroundW;
    const int H = assets_.layout().backgroundH;
    GameOverRects r;
    r.scale = std::max(0.70f, std::min(float(W) / 1273.0f, float(H) / 890.0f));
    const float s = r.scale;

    r.panel.w = 333.0f * s;
    r.panel.h = 268.0f * s;
    r.panel.x = (float(W) - r.panel.w) * 0.5f;
    r.panel.y = (float(H) - r.panel.h) * 0.5f;

    auto at = [&](float x, float y, float w, float h) {
        return SDL_FRect{r.panel.x + x * s, r.panel.y + y * s, w * s, h * s};
    };
    r.image = at(8, 8, 320, 119);
    r.label4 = at(8, 136, 124, 15);
    r.label10 = at(144, 136, 181, 15);
    r.label1 = at(8, 168, 321, 33);
    r.label2 = at(8, 208, 321, 25);
    r.ok = at(128, 240, 75, 25);
    r.more = at(216, 240, 113, 25);

    r.labelSize = std::max(8, int(std::lround(11.0f * s)));
    r.bodySize = std::max(9, int(std::lround(13.0f * s)));
    r.buttonSize = std::max(8, int(std::lround(11.0f * s)));
    return r;
}

void App::drawGameOver() {
    const GameOverRects r = gameOverRects();
    const float s = r.scale;

    // A soft drop shadow replaces the Win32 window frame; no full-canvas dim,
    // because the original leaves the finished board visible behind the form.
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 100);
    SDL_FRect shadow{r.panel.x + 4.0f * s, r.panel.y + 5.0f * s,
                     r.panel.w, r.panel.h};
    SDL_RenderFillRect(renderer_, &shadow);

    // TGameOverForm.Color = 0x8E6441 (TColor is 0x00BBGGRR), i.e. RGB(65,100,142).
    SDL_SetRenderDrawColor(renderer_, 65, 100, 142, 255);
    SDL_RenderFillRect(renderer_, &r.panel);
    SDL_SetRenderDrawColor(renderer_, 214, 226, 242, 255);
    SDL_RenderLine(renderer_, r.panel.x, r.panel.y,
                   r.panel.x + r.panel.w - 1, r.panel.y);
    SDL_RenderLine(renderer_, r.panel.x, r.panel.y,
                   r.panel.x, r.panel.y + r.panel.h - 1);
    SDL_SetRenderDrawColor(renderer_, 18, 28, 45, 255);
    SDL_RenderLine(renderer_, r.panel.x + r.panel.w - 1, r.panel.y,
                   r.panel.x + r.panel.w - 1, r.panel.y + r.panel.h - 1);
    SDL_RenderLine(renderer_, r.panel.x, r.panel.y + r.panel.h - 1,
                   r.panel.x + r.panel.w - 1, r.panel.y + r.panel.h - 1);

    if (SDL_Texture* art = assets_.gameOverArt()) {
        SDL_RenderTexture(renderer_, art, nullptr, &r.image);
    } else {
        // Text fallback when the runtime bitmap has not been extracted.
        SDL_SetRenderDrawColor(renderer_, 28, 44, 70, 255);
        SDL_RenderFillRect(renderer_, &r.image);
        drawTextShadow("GAME OVER!", r.image.x + r.image.w * 0.5f,
                       r.image.y + r.image.h * 0.32f,
                       std::max(16, int(std::lround(30.0f * s))),
                       SDL_Color{255, 210, 120, 255}, 1);
    }

    const SDL_Color white{255, 255, 255, 255};
    const SDL_Color muted{218, 228, 242, 255};
    const char* moveLabel = "Highest-Scoring Move:";
    int moveSize = r.labelSize;
    // The original label is 124 px wide and the value starts at x=144.  Shrink
    // by a point if the port's TTF metrics would run into the value.
    while (moveSize > 7 &&
           textWidth(moveLabel, moveSize) > r.label10.x - r.label4.x - 2.0f) {
        --moveSize;
    }
    auto baseline = [&](const SDL_FRect& box, int size) {
        return box.y + std::max(0.0f, (box.h - float(size) * 1.18f) * 0.5f);
    };
    drawText(moveLabel, r.label4.x + 1.0f * s, baseline(r.label4, moveSize),
             moveSize, white);
    drawText(std::to_string(game_.highestMoveScore()) + " Points",
             r.label10.x + 1.0f * s, baseline(r.label10, moveSize), moveSize, white);

    // Label1/Label2 were left empty by the original at a zero score.  Show the
    // final score once one exists, plus the local best, without inventing a
    // highscore-name flow that is not implemented yet.
    if (game_.score() > 0) {
        drawText("You scored " + std::to_string(game_.score()) + " points.",
                 r.label1.x + 1.0f * s, baseline(r.label1, r.bodySize),
                 r.bodySize, white);
        drawText("Best: " + std::to_string(std::max(game_.score(),
                                                   bestScore(game_.level().handle))),
                 r.label2.x + 1.0f * s, baseline(r.label2, r.labelSize),
                 r.labelSize, muted);
    }
}

void App::drawSettings() {
    const float W = float(logicalWidth());
    const float H = float(logicalHeight());
    SDL_SetRenderDrawColor(renderer_, 4, 8, 15, 170);
    SDL_FRect overlay{0, 0, W, H};
    SDL_RenderFillRect(renderer_, &overlay);
    drawPanel(W * 0.12f, H * 0.06f, W * 0.76f, H * 0.86f);

    drawTextShadow("PORT SETTINGS", W * 0.5f, H * 0.09f,
                   std::max(14, int(H * 0.053f)), SDL_Color{235, 245, 255, 255}, 1);
    drawText("Music and FX volume: Sound Volume menu.",
             W * 0.5f, H * 0.20f, std::max(9, int(H * 0.024f)),
             SDL_Color{180, 200, 220, 230}, 1);
}

HighscoreRects App::highscoreRects() const {
    const float W = float(std::max(1, logicalWidth()));
    const float H = float(std::max(1, logicalHeight()));
    HighscoreRects r;
    r.scale = std::max(0.55f, std::min(W * 0.96f / 626.0f, H * 0.92f / 410.0f));
    const float s = r.scale;

    r.panel.w = 626.0f * s;
    r.panel.h = 410.0f * s;
    r.panel.x = (W - r.panel.w) * 0.5f;
    r.panel.y = (H - r.panel.h) * 0.5f;

    auto at = [&](float x, float y, float w, float h) {
        return SDL_FRect{r.panel.x + x * s, r.panel.y + y * s, w * s, h * s};
    };
    r.localPanel = at(8, 8, 270, 281);
    r.internetPanel = at(287, 8, 332, 281);
    r.difficultyPanel = at(8, 288, 611, 49);
    r.datePanel = at(8, 352, 611, 20);

    r.localTitle = at(13, 16, 140, 19);
    r.localHelp = at(16, 40, 257, 49);
    r.localList = at(15, 96, 256, 186);
    r.internetTitle = at(292, 16, 156, 19);
    r.internetHelp = at(295, 40, 321, 49);
    r.internetList = at(294, 96, 318, 186);

    r.difficultyLabel = at(16, 296, 113, 49);
    r.difficultyCaption = at(16, 314, 72, 13);
    r.modeRadios[0] = at(136, 304, 89, 17);   // Kid's Mode
    r.modeRadios[1] = at(264, 304, 86, 17);   // Easy
    r.modeRadios[2] = at(387, 304, 108, 17);  // regular
    r.modeRadios[3] = at(136, 320, 113, 17);  // difficult
    r.modeRadios[4] = at(264, 320, 113, 17);  // pro
    r.modeRadios[5] = at(501, 304, 116, 17);  // Normal Light
    r.modeRadios[6] = at(387, 320, 97, 17);   // Custom
    r.modeRadios[7] = at(501, 320, 113, 17);  // time-based

    r.dateCaption = at(16, 352, 83, 13);
    r.thisMonth = at(136, 352, 198, 17);
    r.allTime = at(389, 352, 220, 17);

    r.ok = at(96, 380, 75, 25);
    r.download = at(192, 380, 329, 25);
    r.help = at(544, 380, 75, 25);

    r.titleSize = std::max(9, int(std::lround(13.0f * s)));
    r.bodySize = std::max(8, int(std::lround(10.0f * s)));
    // The original Date column is 57 px wide; DejaVu at 10 px clips the day.
    r.listSize = std::max(8, int(std::lround(9.0f * s)));
    r.buttonSize = std::max(8, int(std::lround(11.0f * s)));
    r.radioSize = std::max(8, int(std::lround(10.0f * s)));
    return r;
}

void App::drawHighscores() {
    const HighscoreRects r = highscoreRects();
    const float s = r.scale;

    SDL_SetRenderDrawColor(renderer_, 4, 8, 15, 150);
    SDL_FRect overlay{0, 0, float(logicalWidth()), float(logicalHeight())};
    SDL_RenderFillRect(renderer_, &overlay);

    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 90);
    SDL_FRect shadow{r.panel.x + 4.0f * s, r.panel.y + 5.0f * s,
                     r.panel.w, r.panel.h};
    SDL_RenderFillRect(renderer_, &shadow);

    // THighScoreForm uses Color 0x00B3A38C (RGB 140,163,179) for its panels.
    SDL_SetRenderDrawColor(renderer_, 140, 163, 179, 255);
    SDL_RenderFillRect(renderer_, &r.panel);
    SDL_SetRenderDrawColor(renderer_, 214, 226, 242, 255);
    SDL_RenderLine(renderer_, r.panel.x, r.panel.y,
                   r.panel.x + r.panel.w - 1, r.panel.y);
    SDL_RenderLine(renderer_, r.panel.x, r.panel.y,
                   r.panel.x, r.panel.y + r.panel.h - 1);
    SDL_SetRenderDrawColor(renderer_, 18, 28, 45, 255);
    SDL_RenderLine(renderer_, r.panel.x + r.panel.w - 1, r.panel.y,
                   r.panel.x + r.panel.w - 1, r.panel.y + r.panel.h - 1);
    SDL_RenderLine(renderer_, r.panel.x, r.panel.y + r.panel.h - 1,
                   r.panel.x + r.panel.w - 1, r.panel.y + r.panel.h - 1);

    auto subPanel = [&](const SDL_FRect& p) {
        SDL_SetRenderDrawColor(renderer_, 146, 169, 185, 255);
        SDL_RenderFillRect(renderer_, &p);
        SDL_SetRenderDrawColor(renderer_, 104, 126, 145, 255);
        SDL_RenderRect(renderer_, &p);
    };
    subPanel(r.localPanel);
    subPanel(r.internetPanel);
    subPanel(r.difficultyPanel);
    subPanel(r.datePanel);

    const SDL_Color ink{20, 26, 34, 255};
    const SDL_Color muted{44, 56, 70, 255};
    drawText("Local Highscores:", r.localTitle.x, r.localTitle.y,
             r.titleSize, ink);
    drawText("Internet Highscores:", r.internetTitle.x, r.internetTitle.y,
             r.titleSize, ink);

    const char* localHelp[] = {
        "Here you can see your own highscores for the",
        "selected difficulty. Scores are stored locally",
        "with the name and date they were set.",
    };
    for (int i = 0; i < 3; ++i) {
        drawText(localHelp[i], r.localHelp.x, r.localHelp.y + float(i) * 12.0f * s,
                 r.bodySize, ink);
    }
    const char* internetHelp[] = {
        "Internet highscores are not available in the",
        "open-source port. Scores stay on this machine.",
    };
    for (int i = 0; i < 2; ++i) {
        drawText(internetHelp[i], r.internetHelp.x,
                 r.internetHelp.y + float(i) * 12.0f * s, r.bodySize, ink);
    }

    auto clip = [&](std::string text, float maxWidth, int size) {
        while (!text.empty() && textWidth(text, size) > maxWidth) text.pop_back();
        return text;
    };
    auto drawList = [&](const SDL_FRect& area, const std::vector<std::string>& titles,
                        const std::vector<float>& fractions) {
        const float headerH = 18.0f * s;
        const float rowH = 16.0f * s;
        SDL_FRect header{area.x, area.y, area.w, headerH};
        SDL_SetRenderDrawColor(renderer_, 226, 231, 237, 255);
        SDL_RenderFillRect(renderer_, &header);
        SDL_SetRenderDrawColor(renderer_, 150, 158, 168, 255);
        SDL_RenderRect(renderer_, &header);
        float cx = area.x;
        for (size_t c = 0; c < titles.size(); ++c) {
            const float cw = area.w * fractions[c];
            drawText(clip(titles[c], cw - 4.0f * s, r.listSize),
                     cx + 3.0f * s, area.y + 3.0f * s, r.listSize, ink);
            if (c + 1 < titles.size()) {
                SDL_RenderLine(renderer_, cx + cw, area.y, cx + cw, area.y + area.h);
            }
            cx += cw;
        }
        const int rows = std::max(1, int((area.h - headerH) / rowH));
        for (int i = 0; i < rows; ++i) {
            SDL_FRect row{area.x, area.y + headerH + float(i) * rowH, area.w, rowH};
            SDL_SetRenderDrawColor(renderer_, i % 2 ? 247 : 255, i % 2 ? 249 : 255,
                                   i % 2 ? 251 : 255, 255);
            SDL_RenderFillRect(renderer_, &row);
        }
        SDL_SetRenderDrawColor(renderer_, 170, 176, 184, 255);
        SDL_RenderRect(renderer_, &area);
    };

    drawList(r.localList, {"Name", "Date", "Points"}, {119.0f / 256.0f,
                                                       57.0f / 256.0f,
                                                       70.0f / 256.0f});

    std::vector<const HighscoreEntry*> rows;
    auto it = highscores_.find(highscoreMode_);
    if (it != highscores_.end()) {
        const std::string month = currentMonth();
        for (const HighscoreEntry& e : it->second) {
            if (highscoreThisMonth_ && e.date.rfind(month, 0) != 0) continue;
            rows.push_back(&e);
            if (rows.size() >= 10) break;
        }
    }
    const float localHeaderH = 18.0f * s;
    const float localRowH = 16.0f * s;
    const float nameW = r.localList.w * (119.0f / 256.0f);
    const float dateW = r.localList.w * (57.0f / 256.0f);
    for (size_t i = 0; i < rows.size(); ++i) {
        const HighscoreEntry& e = *rows[i];
        const float y = r.localList.y + localHeaderH + float(i) * localRowH + 2.0f * s;
        drawText(clip(e.name, nameW - 6.0f * s, r.listSize),
                 r.localList.x + 3.0f * s, y, r.listSize, ink);
        drawText(clip(e.date, dateW - 6.0f * s, r.listSize),
                 r.localList.x + nameW + 3.0f * s, y, r.listSize, muted);
        drawText(std::to_string(e.score),
                 r.localList.x + nameW + dateW + 3.0f * s, y, r.listSize, ink);
    }
    if (rows.empty()) {
        drawText("No scores recorded yet.",
                 r.localList.x + r.localList.w * 0.5f,
                 r.localList.y + localHeaderH + 12.0f * s, r.listSize, muted, 1);
    }

    drawList(r.internetList, {"Name", "Country", "Date", "Points"},
             {94.0f / 314.0f, 90.0f / 314.0f, 60.0f / 314.0f, 70.0f / 314.0f});
    const std::string notice = highscoreNotice_.empty()
        ? "Internet highscores are offline in this port."
        : highscoreNotice_;
    drawText(clip(notice, r.internetList.w - 12.0f * s, r.listSize),
             r.internetList.x + 6.0f * s,
             r.internetList.y + 18.0f * s + 10.0f * s, r.listSize, muted);

    drawText("Select which highscores should be displayed:",
             r.difficultyLabel.x, r.difficultyLabel.y, r.bodySize, ink);
    drawText("Difficulty Level:", r.difficultyCaption.x, r.difficultyCaption.y,
             r.bodySize, ink);
    drawText("Select a Date:", r.dateCaption.x, r.dateCaption.y,
             r.bodySize, ink);
}

void App::drawHelp() {
    const float W = float(logicalWidth());
    const float H = float(logicalHeight());
    SDL_SetRenderDrawColor(renderer_, 4, 8, 15, 170);
    SDL_FRect overlay{0, 0, W, H};
    SDL_RenderFillRect(renderer_, &overlay);
    drawPanel(W * 0.06f, H * 0.05f, W * 0.88f, H * 0.88f);

    const char* title = "HOW TO PLAY";
    std::vector<std::string> lines;
    if (helpPage_ == 1) {
        title = "STRATEGY HINTS";
        lines = {
            "Plan two moves ahead; the preview column shows what is coming.",
            "Keep routes open through the middle of the board.",
            "Build rows that clear two lines at once for a combo.",
            "Specials are wildcards. Save them for a crowded board.",
            "In time mode, long rows and combos are worth more time.",
            "Avoid filling corners unless you are setting up a clear.",
        };
    } else if (helpPage_ == 2) {
        title = "DETAILED GAME RULES";
        lines = {
            "A piece moves to any reachable empty cell through empty neighbours.",
            "A row, column, or diagonal of 5 or more matching balls clears.",
            "Regular balls match by colour; two-colour balls match either colour.",
            "Jokers and other specials are wildcards but a row needs one real colour.",
            "Diagonal clears score as if the row were one ball longer.",
            "Clearing moves do not spawn new balls and build a combo multiplier.",
            "Dynamite clears all remaining balls of the row's most frequent colour.",
            "Paint bucket repaints the surrounding 5x5 area.",
            "Fan blows the first ball it finds to the far end of its line.",
            "Hourglass adds 15 seconds in time mode.",
        };
    } else if (helpPage_ == 3) {
        title = "ABOUT";
        lines = {
            "Arcade Lines — Open Source Port",
            "",
            "A clean-room reimplementation of Arcade Lines 1.81.",
            "Original game by Adrian Grigore / Lobstersoft.",
            "This project is not affiliated with or endorsed by Lobstersoft.",
            "",
            "Original art and audio are loaded at runtime from your own",
            "Arcade Lines installation and are not distributed with the port.",
            "",
            "Port code is open source under the GNU GPL. See LICENSE.",
        };
    } else {
        lines = {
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
        };
    }
    drawTextShadow(title, W * 0.5f, H * 0.07f,
                   std::max(15, int(H * 0.052f)), SDL_Color{235, 245, 255, 255}, 1);
    const int size = std::max(9, int(H * 0.025f));
    float y = H * 0.17f;
    const float step = H * 0.046f;
    for (const auto& s : lines) {
        drawText(s, W * 0.09f, y, size, SDL_Color{215, 225, 240, 240});
        y += step;
    }
}

void App::drawButton(const UIButton& b) {
    const float hoverY = mouseY_ - (ribbonInset() ? float(MENU_BAR_H) : 0.0f);
    const bool hover = pointInRect(mouseX_, hoverY, b.rect);
    SDL_FRect r = b.rect;

    if (b.style == 1) {
        // Primary launcher action: a lit, slightly raised blue slab.
        SDL_FRect shadow{r.x, r.y + 3, r.w, r.h};
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 110);
        SDL_RenderFillRect(renderer_, &shadow);

        const SDL_Color top = hover ? SDL_Color{64, 142, 224, 255}
                                   : SDL_Color{42, 111, 190, 255};
        const SDL_Color bottom = hover ? SDL_Color{28, 82, 150, 255}
                                      : SDL_Color{19, 62, 122, 255};
        drawGradientRect(r.x, r.y, r.w, r.h, top, bottom);
        SDL_SetRenderDrawColor(renderer_, hover ? 150 : 105, hover ? 215 : 175,
                               hover ? 255 : 235, 255);
        SDL_RenderRect(renderer_, &r);
        SDL_SetRenderDrawColor(renderer_, 255, 255, 255, hover ? 70 : 38);
        SDL_RenderLine(renderer_, r.x + 1, r.y + 1, r.x + r.w - 1, r.y + 1);
        drawText(b.label, r.x + r.w / 2, r.y + (r.h - b.size) / 2 - 2, b.size,
                 SDL_Color{248, 252, 255, 255}, 1);
        return;
    }

    if (b.style == 2) {
        // Secondary launcher action: quiet glass tile.
        const SDL_Color top = hover ? SDL_Color{37, 58, 84, 245}
                                    : SDL_Color{22, 32, 48, 235};
        const SDL_Color bottom = hover ? SDL_Color{23, 39, 60, 245}
                                       : SDL_Color{13, 20, 31, 235};
        drawGradientRect(r.x, r.y, r.w, r.h, top, bottom);
        SDL_SetRenderDrawColor(renderer_, hover ? 105 : 56, hover ? 175 : 80,
                               hover ? 235 : 112, 255);
        SDL_RenderRect(renderer_, &r);
        drawText(b.label, r.x + r.w / 2, r.y + (r.h - b.size) / 2 - 1, b.size,
                 hover ? SDL_Color{255, 255, 255, 255}
                       : SDL_Color{196, 211, 230, 255}, 1);
        return;
    }

    if (b.style == 3) {
        // Compact mode arrow.
        drawGradientRect(r.x, r.y, r.w, r.h,
                         hover ? SDL_Color{44, 78, 122, 255}
                               : SDL_Color{24, 38, 58, 255},
                         hover ? SDL_Color{27, 51, 86, 255}
                               : SDL_Color{14, 23, 36, 255});
        SDL_SetRenderDrawColor(renderer_, hover ? 120 : 62, hover ? 190 : 88,
                               hover ? 250 : 120, 255);
        SDL_RenderRect(renderer_, &r);
        drawText(b.label, r.x + r.w / 2, r.y + (r.h - b.size) / 2 - 2, b.size,
                 SDL_Color{230, 241, 255, 255}, 1);
        return;
    }

    if (b.style == 4) {
        // Classic bevel used by the original VCL game-over dialog.  This is
        // still port-rendered, not a native control.
        SDL_SetRenderDrawColor(renderer_, hover ? 226 : 212, hover ? 221 : 208,
                               hover ? 210 : 200, 255);
        SDL_RenderFillRect(renderer_, &r);
        SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 255);
        SDL_RenderLine(renderer_, r.x, r.y, r.x + r.w - 1, r.y);
        SDL_RenderLine(renderer_, r.x, r.y, r.x, r.y + r.h - 1);
        SDL_SetRenderDrawColor(renderer_, 92, 92, 92, 255);
        SDL_RenderLine(renderer_, r.x + r.w - 1, r.y,
                       r.x + r.w - 1, r.y + r.h - 1);
        SDL_RenderLine(renderer_, r.x, r.y + r.h - 1,
                       r.x + r.w - 1, r.y + r.h - 1);
        const float ty = r.y + std::max(0.0f, (r.h - float(b.size) * 1.18f) * 0.5f);
        drawText(b.label, r.x + r.w / 2, ty, b.size, SDL_Color{16, 18, 22, 255}, 1);
        return;
    }

    if (b.style == 5) {
        // DFM radio button: a small white circle with a dark dot when checked.
        const float rad = std::max(3.0f, float(b.size) * 0.45f);
        const float cx = r.x + rad + 2.0f;
        const float cy = r.y + r.h * 0.5f;
        auto fillCircle = [&](float x, float y, float radius, SDL_Color color) {
            SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
            for (int dy = int(-radius); dy <= int(radius); ++dy) {
                const float dx = std::sqrt(std::max(0.0f,
                    radius * radius - float(dy) * float(dy)));
                SDL_RenderLine(renderer_, x - dx, y + float(dy), x + dx, y + float(dy));
            }
        };
        fillCircle(cx, cy, rad, SDL_Color{250, 250, 250, 255});
        SDL_SetRenderDrawColor(renderer_, 46, 52, 60, 255);
        for (int i = 0; i < 20; ++i) {
            const float a0 = float(i) * 6.2831853f / 20.0f;
            const float a1 = float(i + 1) * 6.2831853f / 20.0f;
            SDL_RenderLine(renderer_, cx + std::cos(a0) * rad,
                           cy + std::sin(a0) * rad,
                           cx + std::cos(a1) * rad,
                           cy + std::sin(a1) * rad);
        }
        if (b.checked) {
            fillCircle(cx, cy, rad * 0.45f, SDL_Color{30, 36, 44, 255});
        }
        const float ty = r.y + std::max(0.0f, (r.h - float(b.size) * 1.18f) * 0.5f);
        drawText(b.label, r.x + rad * 2.0f + 6.0f, ty, b.size,
                 SDL_Color{20, 26, 34, 255});
        return;
    }

    SDL_SetRenderDrawColor(renderer_, hover ? 45 : 28, hover ? 78 : 44, hover ? 120 : 66, 225);
    SDL_RenderFillRect(renderer_, &r);
    SDL_SetRenderDrawColor(renderer_, hover ? 140 : 80, hover ? 200 : 120, hover ? 255 : 170, 255);
    SDL_RenderRect(renderer_, &r);
    drawText(b.label, r.x + r.w / 2, r.y + (r.h - b.size) / 2 - 1, b.size,
             SDL_Color{235, 245, 255, 255}, 1);
}

void App::drawButtons() {
    for (const UIButton& b : buttons_) {
        if (b.visible) drawButton(b);
    }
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

float App::ribbonScale() const {
    // The ribbon is rasterised at the display's UI scale so 4K text and edges
    // stay sharp, but it is independent of the game canvas, which is always
    // presented at its native skin size.
    int outW = 0;
    int outH = 0;
    if (renderer_) SDL_GetRenderOutputSize(renderer_, &outW, &outH);
    if (outW <= 0 || outH <= 0) return 1.0f;
    const float s = std::min(float(outW) / float(MW), float(outH) / float(MH));
    return std::clamp(s, 1.0f, 2.0f);
}

float App::renderScale() const {
    // The launcher, dialogs, and ribbon use a continuous UI scale so their
    // logical canvas fills the window.  The game canvas is drawn separately at
    // native size, so this scale never resamples the board.
    switch (screen_) {
    case Screen::Menu:
    case Screen::Settings:
    case Screen::Highscores:
    case Screen::Statistics:
    case Screen::Help: {
        int outW = 0;
        int outH = 0;
        if (renderer_) SDL_GetRenderOutputSize(renderer_, &outW, &outH);
        if (outW > 0 && outH > 0) {
            const float s = std::min(float(outW) / float(MW), float(outH) / float(MH));
            return std::max(1.0f, s);
        }
        return float(std::max(1, uiScale_));
    }
    case Screen::Playing:
    case Screen::Paused:
    case Screen::GameOver:
        return ribbonScale();
    default:
        return 1.0f;
    }
}

int App::logicalWidth() const {
    if (screen_ == Screen::Menu || screen_ == Screen::Settings ||
        screen_ == Screen::Highscores || screen_ == Screen::Statistics ||
        screen_ == Screen::Help) {
        int outW = 0;
        int outH = 0;
        if (renderer_) SDL_GetRenderOutputSize(renderer_, &outW, &outH);
        if (outW > 0) return std::max(320, int(std::lround(float(outW) / renderScale())));
        return screen_ == Screen::Menu ? MW : LW;
    }
    if (screen_ == Screen::Playing || screen_ == Screen::Paused || screen_ == Screen::GameOver) {
        int outW = 0;
        int outH = 0;
        if (renderer_) SDL_GetRenderOutputSize(renderer_, &outW, &outH);
        if (outW > 0) return std::max(320, int(std::lround(float(outW) / ribbonScale())));
        return assets_.layout().backgroundW;
    }
    return LW;
}

int App::logicalHeight() const {
    if (screen_ == Screen::Menu || screen_ == Screen::Settings ||
        screen_ == Screen::Highscores || screen_ == Screen::Statistics ||
        screen_ == Screen::Help) {
        int outW = 0;
        int outH = 0;
        if (renderer_) SDL_GetRenderOutputSize(renderer_, &outW, &outH);
        if (outH > 0) return std::max(240, int(std::lround(float(outH) / renderScale())));
        return screen_ == Screen::Menu ? MH : LH;
    }
    if (screen_ == Screen::Playing || screen_ == Screen::Paused || screen_ == Screen::GameOver) {
        int outW = 0;
        int outH = 0;
        if (renderer_) SDL_GetRenderOutputSize(renderer_, &outW, &outH);
        if (outH > 0) return std::max(240, int(std::lround(float(outH) / ribbonScale())));
        return assets_.layout().backgroundH + MENU_BAR_H;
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

void App::ensureGameFrame(int w, int h) {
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

void App::ensurePathLayer(int w, int h) {
    if (pathLayer_ && pathLayerW_ == w && pathLayerH_ == h) return;
    if (pathLayer_) SDL_DestroyTexture(pathLayer_);
    pathLayer_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32,
                                   SDL_TEXTUREACCESS_TARGET, w, h);
    pathLayerW_ = w;
    pathLayerH_ = h;
    if (pathLayer_) {
        SDL_SetTextureScaleMode(pathLayer_, SDL_SCALEMODE_NEAREST);
        SDL_SetTextureBlendMode(pathLayer_, SDL_BLENDMODE_BLEND);
    }
}

bool App::ribbonInset() const {
    return screen_ == Screen::Playing || screen_ == Screen::Paused ||
           screen_ == Screen::GameOver;
}

void App::renderFrame(int w, int h) {
    SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
    if (ribbonInset()) {
        // Render the untouched native-size canvas into its own target, then
        // composite it below the ribbon.  This keeps the set3 pixel alignment
        // and gives the game a permanent, crisp menu strip.
        const int gw = assets_.layout().backgroundW;
        const int gh = assets_.layout().backgroundH;
        ensureGameFrame(gw, gh);

        textScale_ = 1.0f;
        viewW_ = gw;
        viewH_ = gh;
        SDL_SetRenderTarget(renderer_, gameFrame_);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
        SDL_RenderClear(renderer_);
        drawBackground();
        drawGame();
        if (screen_ == Screen::Paused) drawPaused();
        if (screen_ == Screen::GameOver) drawGameOver();
        drawButtons();

        const float rs = renderScale();
        const int ribbonPx = std::max(1, int(std::lround(float(MENU_BAR_H) * rs)));
        const int fw = frameWidth();
        const int fh = frameHeight();
        gameOriginX_ = std::max(0, (fw - gw) / 2);
        gameOriginY_ = ribbonPx + std::max(0, (fh - ribbonPx - gh) / 2);
        ensureFrame(fw, fh);
        viewW_ = w;
        viewH_ = h;
        SDL_SetRenderTarget(renderer_, frame_);
        SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
        SDL_RenderClear(renderer_);
        SDL_FRect canvas{float(gameOriginX_), float(gameOriginY_),
                         float(gw), float(gh)};
        SDL_RenderTexture(renderer_, gameFrame_, nullptr, &canvas);
        textScale_ = rs;
        SDL_SetRenderScale(renderer_, rs, rs);
        drawMenuBar();
        SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
        return;
    }

    const float rs = renderScale();
    textScale_ = rs;
    ensureFrame(frameWidth(), frameHeight());
    viewW_ = w;
    viewH_ = h;
    SDL_SetRenderTarget(renderer_, frame_);
    SDL_SetRenderScale(renderer_, rs, rs);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);

    drawBackground();

    switch (screen_) {
    case Screen::Menu: drawMenu(); break;
    case Screen::Playing: drawGame(); break;
    case Screen::Paused: drawGame(); drawPaused(); break;
    case Screen::GameOver: drawGame(); drawGameOver(); break;
    case Screen::Settings: drawSettings(); break;
    case Screen::Highscores: drawHighscores(); break;
    case Screen::Statistics: drawStatistics(); break;
    case Screen::Help: drawHelp(); break;
    }

    if (menuBarVisible()) drawMenuBar();
    drawButtons();
    SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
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

    const int fw = frameWidth();
    const int fh = frameHeight();
    const ViewTransform t = computeViewTransform(outW, outH, fw, fh);
    const float dstW = float(fw) * t.scale;
    const float dstH = float(fh) * t.scale;
    SDL_FRect dst{t.ox, t.oy, dstW, dstH};

    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    SDL_RenderTexture(renderer_, frame_, nullptr, &dst);
}

void App::toLogical(float wx, float wy, float& lx, float& ly) const {
    // Convert window points (which differ from render pixels on HiDPI) before
    // applying the native-frame letterbox transform.
    float rx = wx;
    float ry = wy;
    SDL_RenderCoordinatesFromWindow(renderer_, wx, wy, &rx, &ry);
    int outW = 0;
    int outH = 0;
    SDL_GetRenderOutputSize(renderer_, &outW, &outH);
    const int w = frameWidth();
    const int h = frameHeight();
    const ViewTransform t = computeViewTransform(outW, outH, w, h);

    if (ribbonInset()) {
        // The ribbon and the game canvas use different scales: the ribbon is
        // rasterised at the UI scale across the window, while the game stays at
        // native size.  Report ribbon coordinates above the strip and native
        // game coordinates below it (offset by MENU_BAR_H for cellAt()).
        const float rs = ribbonScale();
        const int ribbonPx = std::max(1, int(std::lround(float(MENU_BAR_H) * rs)));
        const int gw = assets_.layout().backgroundW;
        const int gh = assets_.layout().backgroundH;
        const int ox = std::max(0, (outW - gw) / 2);
        const int oy = ribbonPx + std::max(0, (outH - ribbonPx - gh) / 2);
        if (ry - t.oy < float(ribbonPx)) {
            lx = (rx - t.ox) / rs;
            ly = (ry - t.oy) / rs;
        } else {
            lx = rx - t.ox - float(ox);
            ly = float(MENU_BAR_H) + (ry - t.oy - float(oy));
        }
        return;
    }

    // The frame is the logical layout multiplied by the continuous UI scale.
    const float s = t.scale * renderScale();
    lx = (rx - t.ox) / s;
    ly = (ry - t.oy) / s;
}

void App::render() {
    const int w = logicalWidth();
    const int h = logicalHeight();
    renderFrame(w, h);
    presentFrame(w, h);
}

int App::run() {
    Uint64 last = SDL_GetPerformanceCounter();
    const double perfFreq = double(SDL_GetPerformanceFrequency());
    double accumulator = 0.0;
    while (running_) {
        buildUI();

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                running_ = false;
            } else if (e.type == SDL_EVENT_KEY_DOWN) {
                const SDL_Keycode key = e.key.key;
                const bool ctrl = (e.key.mod & SDL_KMOD_CTRL) != 0;
                const bool alt = (e.key.mod & SDL_KMOD_ALT) != 0;
                if (screen_ == Screen::GameOver &&
                    (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE)) {
                    // Enter and Esc both dismiss the original modal.
                    onButton(510);
                } else if (key == SDLK_ESCAPE) {
                    if (!menuPath_.empty()) closeMenus();
                    else if (screen_ == Screen::Playing) screen_ = Screen::Paused;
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
                        if (game_.undo()) {
                            audio_.play("plop_away", 0.85f);
                            sessionDirty_ = true;
                        } else {
                            audio_.play("error", 0.4f);
                        }
                    }
                } else if (ctrl && key == SDLK_N) {
                    startGame(selectedLevel_);
                } else if (ctrl && key == SDLK_Q) {
                    running_ = false;
                } else if (key == SDLK_F1) {
                    returnScreen_ = screen_;
                    helpPage_ = 0;
                    screen_ = Screen::Help;
                    applyWindowSize();
                } else if (alt && screen_ == Screen::Menu) {
                    const auto& model = mainMenuModel(false);
                    for (int i = 0; i < int(model.size()); ++i) {
                        const std::string label = menuDisplayLabel(model[i].label);
                        if (label.empty()) continue;
                        const char accel = char(std::tolower(static_cast<unsigned char>(label[0])));
                        if (key == SDL_Keycode(accel)) {
                            menuPath_ = {i};
                            break;
                        }
                    }
                }
            } else if (e.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED ||
                       e.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
                       e.type == SDL_EVENT_DISPLAY_CONTENT_SCALE_CHANGED ||
                       e.type == SDL_EVENT_DISPLAY_USABLE_BOUNDS_CHANGED ||
                       e.type == SDL_EVENT_WINDOW_SHOWN) {
                // Moving between monitors with different DPI or usable bounds
                // must re-query the window's display and re-centre the frame.
                refreshDisplayMetrics();
                applyWindowSize();
            } else if (e.type == SDL_EVENT_MOUSE_MOTION) {
                float lx = 0, ly = 0;
                toLogical(e.motion.x, e.motion.y, lx, ly);
                mouseX_ = lx;
                mouseY_ = ly;
                if (menuBarVisible()) handleMenuMotion(lx, ly);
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

        if (screen_ != lastScreen_) {
            lastScreen_ = screen_;
            applyWindowSize();
        }

        const Uint64 now = SDL_GetPerformanceCounter();
        double frame = double(now - last) / perfFreq;
        last = now;
        // Cap a stalled frame so the accumulator cannot spiral; a long
        // minimised/backgrounded gap simply drops the missed time.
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
        // Let the move animation finish so matches resolve on arrival, exactly
        // as they do during interactive play. Use the actual duration because
        // long corner paths can take more than a second.
        game.updateAnimations(game.moveAnim().duration + 0.01f);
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
    if (ribbonInset()) mouseY_ += float(MENU_BAR_H);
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

    // The original RNG is the compiler runtime's 32-bit LCG.  srand() stores
    // the seed and advances once, so the first rand() after srand(1) is 130.
    {
        OriginalRng r;
        r.srand(1);
        check(r.state == 0x015A4E36u, "srand advances the LCG once");
        const uint32_t expected[] = {130, 10982, 1090, 11656, 7117, 17595};
        bool sequence = true;
        for (uint32_t value : expected) {
            if (r.next() != value) sequence = false;
        }
        check(sequence, "LCG sequence matches the original rand()");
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
        check(same, "same seed reproduces the start board");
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
    // run on its other side.  This is the reported 8th-column failure:
    // red / joker / yellow / yellow / yellow / yellow must dissolve.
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
    // A joker cannot bridge two unrelated colours: every ball in the run must
    // fit the coloured anchor ball (TColoredBall::FitsTogetherWith).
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
    // Fan blows the first ball outward to the farthest empty cell.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(0, 0, kind(PieceKind::Propeller));
        g.debugSet(0, 2, reg(1));
        g.debugResolve();
        check(g.at(0, 8).kind == PieceKind::Regular && g.at(0, 8).color == 1,
              "fan blows ball to far end");
        check(g.at(0, 2).empty(), "fan vacates origin");
    }
    // Fan direction order: N, S, NE, SW, E, W, SE, NW.  E is checked before
    // W, so the east ball is blown and the west ball stays.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int y = 0; y < 4; ++y) g.debugSet(4, y, reg(2));
        g.debugSet(4, 4, kind(PieceKind::Propeller));
        g.debugSet(5, 4, reg(1)); // east
        g.debugSet(3, 4, reg(1)); // west
        g.debugResolve();
        check(g.at(8, 4).kind == PieceKind::Regular && g.at(8, 4).color == 1,
              "fan checks east before west");
        check(g.at(5, 4).empty(), "fan vacates the east ball's origin");
        check(g.at(3, 4).kind == PieceKind::Regular && g.at(3, 4).color == 1,
              "fan leaves the west ball alone");
    }
    // The fan's own row is still on the board when it fires.  The nearest ball
    // in that row is blown to the far end before the structure is removed.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 4; ++x) g.debugSet(x, 4, reg(2));
        g.debugSet(4, 4, kind(PieceKind::Propeller));
        g.debugSet(5, 4, reg(2));
        g.debugResolve();
        check(g.at(8, 4).kind == PieceKind::Regular && g.at(8, 4).color == 2,
              "fan blows a ball from its own row");
        check(g.at(5, 4).empty(), "fan row ball leaves its origin");
    }
    // A ball with no empty cell beyond it cannot be blown; the fan does not
    // fall through to a different direction that has no ball either.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int y = 0; y < 4; ++y) g.debugSet(4, y, reg(2));
        g.debugSet(4, 4, kind(PieceKind::Propeller));
        g.debugSet(5, 4, reg(1));            // east ball
        g.debugSet(6, 4, reg(3));            // blockers: no room beyond
        g.debugSet(7, 4, reg(3));
        g.debugSet(8, 4, reg(3));
        g.debugResolve();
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
    // last regular colour (RandomBallColor = random % (regularColors - 1)).
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 0; x < 4; ++x) g.debugSet(x, 4, reg(2));
        g.debugSet(4, 4, kind(PieceKind::PaintBucket));
        g.debugSet(6, 6, reg(8));            // distance 2: must be repainted
        g.debugSet(7, 7, reg(8));            // distance 3: must be untouched
        Piece tw = two(1, 3);                // blue/white
        g.debugSet(6, 5, tw);                // distance 2: first colour changes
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
    // Dynamite removes two-colour balls that contain the row colour.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(0, 0, kind(PieceKind::Dynamite));
        g.debugSet(8, 8, two(2, 6));         // red/orange: removed
        g.debugSet(8, 7, reg(2));            // red: removed
        g.debugSet(8, 6, reg(1));            // blue: kept
        g.debugResolve();
        check(g.at(8, 8).empty(), "dynamite removes a matching two-colour ball");
        check(g.at(8, 7).empty(), "dynamite removes a matching regular ball");
        check(!g.at(8, 6).empty(), "dynamite keeps unrelated colours");
        // SetStatusForCertainBallColor marks every red ball, including the
        // four row balls.  They explode instead of shrinking.
        check(g.explosions().size() == 6,
              "dynamite explodes the row balls too");
        check(g.dissolves().size() == 1,
              "only the dynamite itself uses the shrink dissolve");
    }
    // A completed row must not disappear until the moving ball arrives.
    {
        Game g; g.start(base()); g.debugClearBoard();
        for (int x = 1; x < 5; ++x) g.debugSet(x, 0, reg(2));
        g.debugSet(0, 1, reg(2));
        g.debugSet(8, 8, reg(1)); // sentinel: keep the board non-empty after the clear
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
    // Undo: a move snapshots the board without consuming a count; a successful
    // undo consumes one, and an empty stack does not consume anything.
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
            g.debugSet(8, 8, reg(1)); // sentinel: board is never empty
            const bool ok = g.move(0, 1, 0, 0);
            check(ok, "schedule clear move accepted");
            g.updateAnimations(g.moveAnim().duration + 0.01f);
        }
        check(g.preview().size() == 2, "clears do not refill the queue");
        check(g.nextNewBalls() == 3, "clears advance the schedule");
    }

    // Sound-event contract (verified against the original's BASS call sites):
    // an injection batch emits exactly one Spawn, and each dissolved structure
    // emits one Clear.  Selection/movement itself is silent.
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
        g.debugSet(8, 8, reg(1)); // sentinel: board is never empty
        g.takeEvents();
        check(g.move(0, 0, 1, 0), "clean move accepted");
        g.updateAnimations(g.moveAnim().duration + 0.01f);
        int spawns = 0, clears = 0;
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
        // The preview queue length follows the spawn schedule and can grow
        // when the board is crowded; it must never exceed the factory's
        // practical capacity.
        if (game.preview().size() > 256) ok = false;
        for (int y = 0; y < Game::N; ++y) {
            for (int x = 0; x < Game::N; ++x) {
                const Piece& p = game.at(x, y);
                if (p.empty()) continue;
                if (p.kind == PieceKind::Regular && (p.color < 0 || p.color > 8)) ok = false;
                if (p.kind == PieceKind::TwoColor && (p.color < 0 || p.color > 8 || p.color2 < 0 || p.color2 > 8)) ok = false;
                if (p.kind == PieceKind::Multiplier && p.mult != 3 && p.mult != 6 && p.mult != 9) ok = false;
                if (p.kind == PieceKind::Propeller && p.movable()) ok = false;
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
    } else if (screen == "settings") {
        settingsReturn_ = Screen::Menu;
        screen_ = Screen::Settings;
    } else if (screen == "highscores") {
        returnScreen_ = Screen::Menu;
        highscoreMode_ = std::clamp(mode, 0, 7);
        screen_ = Screen::Highscores;
    } else if (screen == "statistics") {
        screen_ = Screen::Statistics;
    } else if (screen == "help") {
        returnScreen_ = Screen::Menu;
        screen_ = Screen::Help;
    } else if (screen == "paused") {
        startGame(mode);
        game_.updateAnimations(2.0f);
        screen_ = Screen::Paused;
    } else if (screen == "gameover") {
        // Visual check for the TGameOverForm composition with a non-zero
        // score, so both label rows are exercised.
        startGame(mode);
        game_.debugClearBoard();
        Piece red;
        red.kind = PieceKind::Regular;
        red.color = 2;
        for (int x = 2; x <= 6; ++x) game_.debugSet(x, 4, red);
        game_.debugResolve();
        game_.updateAnimations(2.0f);
        gameOverHandled_ = true;
        screen_ = Screen::GameOver;
    } else if (screen == "score") {
        // Visual check for the score digit + glitzern sparkle at its start.
        startGame(mode);
        game_.debugClearBoard();
        Piece red;
        red.kind = PieceKind::Regular;
        red.color = 2;
        for (int x = 2; x <= 6; ++x) game_.debugSet(x, 4, red);
        game_.debugResolve();
        game_.updateAnimations(0.30f);
        screen_ = Screen::Playing;
    } else {
        startGame(mode);
        screen_ = Screen::Playing;
        if (moves > 0) {
            randomMoves(game_, moves, seed ? seed : 12345);
            handleGameEvents();
        }
        // Settle the start-ball plop and any pending move so a still capture
        // shows full-size pieces.  --move-demo deliberately keeps a move
        // mid-animation.
        if (!moveDemo_) game_.updateAnimations(2.0f);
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
        "  --screen <name>     With --screenshot: menu, game, paused, gameover, score,\n"
        "                      settings, highscores, statistics, help\n"
        "  --path-demo         With --screenshot: select a piece and show a light-blue route\n"
        "  --move-demo         With --screenshot: move along a route and capture mid-animation\n"
        "  --menu-path <i,j>   With --screenshot: open a menu path (top,child,...)\n"
        "  --menu-action <id>  With --screenshot: invoke a menu action id\n"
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
    std::vector<int> menuPath;
    int menuAction = 0;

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
        else if (a == "--menu-path") {
            std::string v; next(v);
            std::stringstream ss(v);
            std::string part;
            while (std::getline(ss, part, ',')) {
                try { menuPath.push_back(std::stoi(part)); } catch (...) {}
            }
        }
        else if (a == "--menu-action") {
            std::string v; next(v);
            try { menuAction = std::stoi(v); } catch (...) {}
        }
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
        app.setMenuPath(menuPath);
        if (menuAction != 0) app.activateMenuForTest(menuAction);
        const int rc = app.screenshot(screenshotPath, mode, seed, moves, screenshotScreen);
        app.shutdown();
        return rc;
    }

    const int rc = app.run();
    app.shutdown();
    return rc;
}
