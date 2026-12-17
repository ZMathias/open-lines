#pragma once

#include <SDL3/SDL.h>

#include "assets.h"
#include "game.h"
#include "level.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

inline constexpr int LW = 578;
inline constexpr int LH = 404;
inline constexpr int MENU_BAR_H = 30;
inline constexpr int MENU_FONT = 12;
inline constexpr float MENU_ROW_H = 24.0f;
inline constexpr float MENU_SIDE_PAD = 10.0f;
// Game logic and animation run at a fixed 120 Hz; rendering stays decoupled.
inline constexpr double FIXED_STEP = 1.0 / 120.0;

enum class Screen {
    Game,
    GameOver,
    Highscores,
    Statistics,
    CustomMode,
    Tutorial,
    StrategyHints,
    DetailedRules,
    About,
    Hint,
    NameEntry,
    Confirm,
    PersonalLetter
};

enum class ConfirmKind {
    None,
    ResumeNotice,
    ModeSwitch,
    CustomApply,
    ResetHighscores,
    ResetStats
};

enum class HintId {
    Combo = 0,
    DragMove,
    InvalidMove,
    TwoColor,
    Joker,
    PaintBucket,
    Dynamite,
    Multiplier,
    Propeller,
    Hourglass,
    Magnet,
    Count
};

// Editable custom level settings matching TLevelDisplayFrame / TLevelSelectionForm.
struct CustomLevelConfig {
    int startBalls = 10;           // 3..70 (CSpinEdit1)
    int minimumRowSize = 5;        // 4..9  (CSpinEdit7)
    int startNewBallsPerMove = 3;  // 2..6  (CSpinEdit8)
    int increaseNMoves = 10;       // 0..10000 (CSpinEdit9)
    int regularColors = 6;         // 6..9  (CSpinEdit10)
    int startUndo = 5;             // 0..10000 (CSpinEdit6)
    int startTimeLeft = 0;         // 0..600 seconds (0 = untimed)
    int twoColorProb = 6;          // 0..10
    int jokerProb = 4;             // 0..10
    int multiplicatorProb = 1;     // 0..10
    int bucketProb = 1;            // 0..10
    int dynamiteProb = 4;          // 0..10
    int propellerProb = 3;         // 0..10
    int hourglassProb = 0;         // 0..10
    int magnetProb = 0;            // 0..10

    bool enableTwoColor = true;
    bool enableJoker = true;
    bool enableMultiplicator = true;
    bool enableBucket = true;
    bool enableDynamite = true;
    bool enablePropeller = true;
    bool enableHourglass = false;
    bool enableMagnet = false;

    void clamp() {
        startBalls = std::clamp(startBalls, 3, 70);
        minimumRowSize = std::clamp(minimumRowSize, 4, 9);
        startNewBallsPerMove = std::clamp(startNewBallsPerMove, 2, 6);
        increaseNMoves = std::clamp(increaseNMoves, 0, 10000);
        regularColors = std::clamp(regularColors, 6, 9);
        startUndo = std::clamp(startUndo, 0, 10000);
        startTimeLeft = std::clamp(startTimeLeft, 0, 600);
        twoColorProb = std::clamp(twoColorProb, 0, 10);
        jokerProb = std::clamp(jokerProb, 0, 10);
        multiplicatorProb = std::clamp(multiplicatorProb, 0, 10);
        bucketProb = std::clamp(bucketProb, 0, 10);
        dynamiteProb = std::clamp(dynamiteProb, 0, 10);
        propellerProb = std::clamp(propellerProb, 0, 10);
        hourglassProb = std::clamp(hourglassProb, 0, 10);
        magnetProb = std::clamp(magnetProb, 0, 10);
    }

    bool equals(const CustomLevelConfig& o) const {
        return startBalls == o.startBalls &&
               minimumRowSize == o.minimumRowSize &&
               startNewBallsPerMove == o.startNewBallsPerMove &&
               increaseNMoves == o.increaseNMoves &&
               regularColors == o.regularColors &&
               startUndo == o.startUndo &&
               startTimeLeft == o.startTimeLeft &&
               twoColorProb == o.twoColorProb &&
               jokerProb == o.jokerProb &&
               multiplicatorProb == o.multiplicatorProb &&
               bucketProb == o.bucketProb &&
               dynamiteProb == o.dynamiteProb &&
               propellerProb == o.propellerProb &&
               hourglassProb == o.hourglassProb &&
               magnetProb == o.magnetProb &&
               enableTwoColor == o.enableTwoColor &&
               enableJoker == o.enableJoker &&
               enableMultiplicator == o.enableMultiplicator &&
               enableBucket == o.enableBucket &&
               enableDynamite == o.enableDynamite &&
               enablePropeller == o.enablePropeller &&
               enableHourglass == o.enableHourglass &&
               enableMagnet == o.enableMagnet;
    }

    static CustomLevelConfig fromLevelData(const LevelData& lvl) {
        CustomLevelConfig cfg;
        cfg.startBalls = lvl.startBalls;
        cfg.minimumRowSize = lvl.minimumRowSize;
        cfg.startNewBallsPerMove = lvl.startNewBallsPerMove;
        cfg.increaseNMoves = lvl.increaseNMoves;
        cfg.regularColors = lvl.regularColors;
        cfg.startUndo = lvl.startUndo;
        cfg.startTimeLeft = lvl.timeBased ? lvl.startTimeLeft : 0;
        cfg.twoColorProb = lvl.twoColorProb;
        cfg.jokerProb = lvl.jokerProb;
        cfg.multiplicatorProb = lvl.multiplicatorProb;
        cfg.bucketProb = lvl.bucketProb;
        cfg.dynamiteProb = lvl.dynamiteProb;
        cfg.propellerProb = lvl.propellerProb;
        cfg.hourglassProb = lvl.hourglassProb;
        cfg.magnetProb = lvl.magnetProb;
        cfg.enableTwoColor = lvl.twoColorProb > 0;
        cfg.enableJoker = lvl.jokerProb > 0;
        cfg.enableMultiplicator = lvl.multiplicatorProb > 0;
        cfg.enableBucket = lvl.bucketProb > 0;
        cfg.enableDynamite = lvl.dynamiteProb > 0;
        cfg.enablePropeller = lvl.propellerProb > 0;
        cfg.enableHourglass = lvl.hourglassProb > 0;
        cfg.enableMagnet = lvl.magnetProb > 0;
        cfg.clamp();
        return cfg;
    }

    LevelData toLevelData(const LevelData& base) const {
        CustomLevelConfig clamped = *this;
        clamped.clamp();
        LevelData d = base;
        d.handle = 6;
        d.name = modeName(6);
        d.timeBased = clamped.startTimeLeft > 0;
        d.startBalls = clamped.startBalls;
        d.minimumRowSize = clamped.minimumRowSize;
        d.regularColors = clamped.regularColors;
        d.startNewBallsPerMove = clamped.startNewBallsPerMove;
        d.currentNewBallsPerMove = clamped.startNewBallsPerMove;
        d.nextMoveNewBalls = clamped.startNewBallsPerMove;
        d.startUndo = clamped.startUndo;
        d.currentUndo = clamped.startUndo;
        d.startTimeLeft = clamped.startTimeLeft;
        d.currentTimeLeft = clamped.startTimeLeft;
        d.increaseNMoves = clamped.increaseNMoves;
        if (clamped.increaseNMoves > 0) {
            d.stepsBallInc = std::max(0, clamped.increaseNMoves - 1);
            d.nextStepsBallInc = clamped.increaseNMoves;
            d.startStepsToNextBallIncrease = 0;
            d.startNextStepsToNextBallIncrease = 0;
        } else {
            d.stepsBallInc = 0;
            d.nextStepsBallInc = 0;
            d.startStepsToNextBallIncrease = 0;
            d.startNextStepsToNextBallIncrease = 0;
        }
        d.twoColorProb = clamped.enableTwoColor ? clamped.twoColorProb : 0;
        d.jokerProb = clamped.enableJoker ? clamped.jokerProb : 0;
        d.multiplicatorProb = clamped.enableMultiplicator ? clamped.multiplicatorProb : 0;
        d.bucketProb = clamped.enableBucket ? clamped.bucketProb : 0;
        d.dynamiteProb = clamped.enableDynamite ? clamped.dynamiteProb : 0;
        d.propellerProb = clamped.enablePropeller ? clamped.propellerProb : 0;
        d.hourglassProb = clamped.enableHourglass ? clamped.hourglassProb : 0;
        d.magnetProb = clamped.enableMagnet ? clamped.magnetProb : 0;
        return d;
    }
};

struct UserSettings {
    int preferredSet = 0; // 0 = auto, 1/2/3 = Small/Medium/Large
    bool autosave = true; // Game > Resume Last Game on Startup
    bool showHints = true;
    float musicVolume = 0.40f;
    float sfxVolume = 0.70f;
    bool musicOn = true;
    bool sfxOn = true;
    bool fullscreen = false;
    bool colorblind = false;
    bool reducedMotion = false;
    bool pathPreview = true;
    bool proceduralGraphics = false;
    std::string assetPack;
    std::string lastPlayerName;
    bool personalLetterShown = false;
    uint32_t shownHintsMask = 0;
    CustomLevelConfig custom{};
};

struct HighscoreEntry {
    int score = 0;
    std::string name;
    std::string date;
};

struct AllTimeStats {
    long long games = 0;
    long long moves = 0;
    long long rows = 0;
    long long balls = 0;
    long long points = 0;
    int longestRow = 0;
    int bestCombo = 0;
    int highestMove = 0;
    std::array<long long, Game::N + 1> rowLengthHist{};
    std::array<long long, 33> comboHist{};
};

struct AssetPackInfo {
    std::string id;
    std::string label;
    std::string path;
};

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

struct ViewTransform {
    float scale = 1.0f;
    float ox = 0.0f;
    float oy = 0.0f;
};

// Integer nearest-neighbour scaling whenever the output is at least as large
// as the native frame; proportional fit only for undersized windows.
inline ViewTransform computeViewTransform(int outW, int outH, int w, int h) {
    ViewTransform t;
    if (outW <= 0 || outH <= 0 || w <= 0 || h <= 0) return t;
    if (outW >= w && outH >= h) {
        t.scale = float(std::max(1, std::min(outW / w, outH / h)));
    } else {
        t.scale = std::min(float(outW) / float(w), float(outH) / float(h));
        if (t.scale <= 0.0f) t.scale = 1.0f;
    }
    t.ox = std::floor((float(outW) - float(w) * t.scale) * 0.5f);
    t.oy = std::floor((float(outH) - float(h) * t.scale) * 0.5f);
    return t;
}

inline bool pointInRect(float x, float y, const SDL_FRect& r) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

inline int modeForMenuIndex(int index) {
    // Kids, Easy, Regular, Regular Light Edition, Difficult, Pro, Custom, Time Based.
    static const int modes[8] = {0, 1, 2, 5, 3, 4, 6, 7};
    return modes[std::clamp(index, 0, 7)];
}

struct UIButton {
    SDL_FRect rect{};
    std::string label;
    int id = 0;
    int size = 14;
    bool visible = true;
    bool checked = false;
    int style = 0;
};

struct UISlider {
    SDL_FRect rect{};
    int id = 0;
    float* value = nullptr;
};

enum MenuId {
    MenuNewGame = 1000,
    MenuUndo = 1001,
    MenuResumeOnStartup = 1002,
    MenuStatistics = 1003,
    MenuHighscores = 1004,
    MenuQuit = 1006,

    MenuModeBase = 1100, // 1100..1107 via modeForMenuIndex(id - MenuModeBase)
    MenuAdjustCustom = 1120,
    MenuShowHints = 1121,

    MenuSize1 = 1300,
    MenuSize2 = 1301,
    MenuSize3 = 1302,
    MenuSizeAuto = 1303,
    MenuFullscreen = 1310,
    MenuPathPreview = 1311,
    MenuColorblind = 1312,
    MenuReducedMotion = 1313,
    MenuPipelineAssets = 1314,
    MenuPipelineProcedural = 1315,
    MenuAssetPackBase = 1320, // 1320..1349 dynamic asset pack selector
    MenuAssetPackMax = 1349,

    MenuSfxToggle = 1350,
    MenuMusicToggle = 1351,
    MenuMusicPctBase = 1400, // 1400..1500 (offset is percentage 0..100)
    MenuSfxPctBase = 1600,   // 1600..1700 (offset is percentage 0..100)

    MenuHowToPlay = 1800,
    MenuStrategyHints = 1801,
    MenuDetailedRules = 1802,
    MenuPersonalLetter = 1803,
    MenuAbout = 1804
};
