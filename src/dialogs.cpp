#include "dialogs.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <utility>

namespace {

constexpr SDL_Color kTitleColor{240, 247, 255, 255};
constexpr SDL_Color kSubtitleColor{160, 186, 218, 255};
constexpr SDL_Color kBodyColor{216, 228, 244, 255};
constexpr SDL_Color kMutedColor{140, 162, 190, 255};
constexpr SDL_Color kAccentColor{104, 196, 255, 255};
constexpr SDL_Color kGoldColor{255, 214, 108, 255};
constexpr SDL_Color kSubPanelFill{13, 21, 35, 228};
constexpr SDL_Color kSubPanelBorder{54, 84, 124, 205};
constexpr SDL_Color kDividerColor{66, 106, 156, 150};

struct StepperSpec {
    const char* label;
    int minVal;
    int maxVal;
    int step;
    int CustomLevelConfig::* field;
};

struct WeightStepperSpec {
    const char* label;
    int minVal;
    int maxVal;
    int step;
    int CustomLevelConfig::* field;
    bool CustomLevelConfig::* enableField;
};

struct CustomPresetSpec {
    int handle;
    const char* label;
};

constexpr std::array<StepperSpec, 7> kRuleSteppers = {{
    {"Start Balls", 3, 70, 1, &CustomLevelConfig::startBalls},
    {"Min Row Size", 4, 9, 1, &CustomLevelConfig::minimumRowSize},
    {"New Balls/Move", 2, 6, 1, &CustomLevelConfig::startNewBallsPerMove},
    {"Inc Every N Moves", 0, 10000, 1, &CustomLevelConfig::increaseNMoves},
    {"Colors", 6, 9, 1, &CustomLevelConfig::regularColors},
    {"Undo Limit", 0, 10000, 1, &CustomLevelConfig::startUndo},
    {"Time Limit (s)", 0, 600, 15, &CustomLevelConfig::startTimeLeft},
}};

constexpr std::array<WeightStepperSpec, 8> kWeightSteppers = {{
    {"Two-Color", 0, 10, 1, &CustomLevelConfig::twoColorProb, &CustomLevelConfig::enableTwoColor},
    {"Joker", 0, 10, 1, &CustomLevelConfig::jokerProb, &CustomLevelConfig::enableJoker},
    {"Multiplier", 0, 10, 1, &CustomLevelConfig::multiplicatorProb, &CustomLevelConfig::enableMultiplicator},
    {"Paint Bucket", 0, 10, 1, &CustomLevelConfig::bucketProb, &CustomLevelConfig::enableBucket},
    {"Dynamite", 0, 10, 1, &CustomLevelConfig::dynamiteProb, &CustomLevelConfig::enableDynamite},
    {"Propeller", 0, 10, 1, &CustomLevelConfig::propellerProb, &CustomLevelConfig::enablePropeller},
    {"Hourglass", 0, 10, 1, &CustomLevelConfig::hourglassProb, &CustomLevelConfig::enableHourglass},
    {"Magnet", 0, 10, 1, &CustomLevelConfig::magnetProb, &CustomLevelConfig::enableMagnet},
}};

constexpr std::array<CustomPresetSpec, 8> kCustomPresets = {{
    {0, "Kids"},
    {1, "Easy"},
    {2, "Regular"},
    {5, "Reg. Lite"},
    {3, "Difficult"},
    {4, "Pro"},
    {6, "Default"},
    {7, "Time Based"},
}};

LevelData resolvePresetLevel(const DialogViewData& data, int handle) {
    if (data.levels) {
        for (const LevelData& lvl : *data.levels) {
            if (lvl.handle == handle) return lvl;
        }
    }
    return defaultLevelData(handle);
}

std::string currentMonthString() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char buf[16] = {0};
    std::strftime(buf, sizeof(buf), "%Y-%m", &tm);
    return buf;
}

std::string trimWhitespace(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string formatDouble1(double v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f", v);
    return buf;
}

ViewMetrics g_vm{};
float g_scrollY = 0.0f;

float dialogBtnH(bool compact, float desktopH, float touchH = 48.0f) {
    return g_vm.touch ? std::max(desktopH, touchH) : desktopH;
    (void)compact;
}

SDL_FRect makeCardRect(float desiredW, float desiredH, int viewW, int viewH,
                       bool fullNarrow = false, bool topAligned = false) {
    if (!g_vm.touch) {
        const float topMargin = float(MENU_BAR_H) + 8.0f;
        const float bottomMargin = 8.0f;
        const float maxW = std::max(260.0f, float(viewW) - 24.0f);
        const float availH = std::max(200.0f, float(viewH) - topMargin - bottomMargin);
        const float w = std::min(desiredW, maxW);
        const float h = std::min(desiredH, availH);
        return SDL_FRect{
            std::floor((float(viewW) - w) * 0.5f),
            std::floor(topMargin + (availH - h) * 0.5f),
            w,
            h
        };
    }
    const float leftMargin = g_vm.insets.left + 8.0f;
    const float rightMargin = g_vm.insets.right + 8.0f;
    const float topMargin = g_vm.insets.top + 8.0f;
    const float bottomMargin = g_vm.insets.bottom + 8.0f;
    const float maxW = std::max(260.0f, float(viewW) - leftMargin - rightMargin);
    const float availH = std::max(200.0f, float(viewH) - topMargin - bottomMargin);
    const float w = g_vm.narrow ? maxW : std::min(desiredW, maxW);
    const float h = (g_vm.narrow && fullNarrow) ? availH : std::min(desiredH, availH);
    const float x = std::floor(leftMargin + (maxW - w) * 0.5f);
    const float y = topAligned ? std::floor(topMargin + 4.0f)
                               : std::floor(topMargin + (availH - h) * 0.5f);
    return SDL_FRect{x, y, w, h};
}

void drawSubPanel(UiDraw& ui, const SDL_FRect& r,
                  SDL_Color fill = kSubPanelFill,
                  SDL_Color border = kSubPanelBorder) {
    SDL_Renderer* ren = ui.renderer();
    if (!ren) return;
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    const SDL_FRect sr = ui.snapRect(r);
    SDL_SetRenderDrawColor(ren, fill.r, fill.g, fill.b, fill.a);
    SDL_RenderFillRect(ren, &sr);
    ui.strokeRect(sr, border, 1.0f);
}

void popUtf8Char(std::string& s) {
    while (!s.empty() && (static_cast<uint8_t>(s.back()) & 0xC0u) == 0x80u) {
        s.pop_back();
    }
    if (!s.empty()) s.pop_back();
}

void eraseFirstUtf8Char(std::string& s) {
    if (s.empty()) return;
    size_t n = 1;
    while (n < s.size() && (static_cast<uint8_t>(s[n]) & 0xC0u) == 0x80u) {
        ++n;
    }
    s.erase(0, n);
}

void drawFittedText(UiDraw& ui, const std::string& text, float x, float y,
                    float maxWidth, int maxSize, int minSize, SDL_Color color,
                    int align = 0) {
    if (text.empty() || maxWidth <= 2.0f) return;
    int sz = maxSize;
    while (sz > minSize && ui.textWidth(text, sz) > maxWidth) {
        --sz;
    }
    std::string shown = text;
    if (ui.textWidth(shown, sz) > maxWidth) {
        while (!shown.empty() && ui.textWidth(shown + "...", sz) > maxWidth) {
            const size_t before = shown.size();
            popUtf8Char(shown);
            if (shown.empty() || shown.size() >= before) break;
        }
        if (shown.empty()) shown = text.substr(0, 1);
        if (shown.size() < text.size()) shown += "...";
    }
    ui.drawText(shown, x, y, sz, color, align);
}

void drawFittedBadge(UiDraw& ui, const SDL_FRect& r, const std::string& label,
                     int maxSize, int minSize, SDL_Color fill,
                     SDL_Color border, SDL_Color textColor) {
    const float maxW = std::max(8.0f, r.w - 10.0f);
    int sz = maxSize;
    while (sz > minSize && ui.textWidth(label, sz) > maxW) {
        --sz;
    }
    std::string shown = label;
    if (ui.textWidth(shown, sz) > maxW) {
        while (!shown.empty() && ui.textWidth(shown + "...", sz) > maxW) {
            const size_t before = shown.size();
            popUtf8Char(shown);
            if (shown.empty() || shown.size() >= before) break;
        }
        if (shown.empty()) shown = label.substr(0, 1);
        if (shown.size() < label.size()) shown += "...";
    }
    ui.drawModernBadge(r, shown, sz, fill, border, textColor);
}

std::string resolveModeName(const DialogViewData& data, int handle) {
    if (data.game && data.game->level().handle == handle &&
        !data.game->level().name.empty()) {
        return data.game->level().name;
    }
    if (data.levels) {
        for (const LevelData& lvl : *data.levels) {
            if (lvl.handle == handle && !lvl.name.empty()) return lvl.name;
        }
    }
    return modeName(handle);
}

void drawHeaderBand(UiDraw& ui, const SDL_FRect& panel, float headerH,
                    const std::string& title, int titleSize,
                    const std::string& subtitle = {}, int subSize = 11,
                    float rightReservedW = 0.0f, float pad = 16.0f) {
    const float bt = ui.borderThickness(1.0f);
    ui.drawGradientRect(panel.x + bt * 2.0f, panel.y + bt * 2.0f,
                        std::max(1.0f, panel.w - bt * 4.0f), headerH,
                        SDL_Color{30, 50, 82, 185}, SDL_Color{16, 26, 44, 40});
    ui.drawHLine(panel.x + pad, panel.x + panel.w - pad, panel.y + headerH, kDividerColor, 1.0f);

    const float maxTextW = std::max(60.0f, panel.w - pad * 2.0f - rightReservedW);
    int sz = titleSize;
    while (sz > 10 && ui.textWidth(title, sz) > maxTextW) --sz;

    if (subtitle.empty()) {
        const float lh = ui.lineHeight(sz);
        drawFittedText(ui, title, panel.x + pad, panel.y + (headerH - lh) * 0.5f,
                       maxTextW, sz, 9, kTitleColor);
    } else {
        int subSz = subSize;
        while (subSz > 8 && ui.textWidth(subtitle, subSz) > maxTextW) --subSz;
        const float th = ui.lineHeight(sz);
        const float sh = ui.lineHeight(subSz);
        const float total = th + 2.0f + sh;
        const float topY = panel.y + std::max(4.0f, (headerH - total) * 0.5f);
        drawFittedText(ui, title, panel.x + pad, topY, maxTextW, sz, 9, kTitleColor);
        drawFittedText(ui, subtitle, panel.x + pad, topY + th + 2.0f,
                       maxTextW, subSz, 8, kSubtitleColor);
    }
}

float measureWrappedHeight(UiDraw& ui, const std::string& text, float maxWidth,
                           int size, float lineSpacing) {
    if (text.empty()) return 0.0f;
    const float step = std::max(float(size) * 1.15f,
                                ui.lineHeight(size) * (lineSpacing * 0.78f));
    float curY = 0.0f;
    size_t pos = 0;
    while (pos <= text.size()) {
        const size_t nl = text.find('\n', pos);
        const std::string para = (nl == std::string::npos)
                                     ? text.substr(pos)
                                     : text.substr(pos, nl - pos);
        if (para.empty()) {
            curY += step * 0.65f;
        } else {
            std::string line;
            size_t i = 0;
            while (i < para.size()) {
                while (i < para.size() && para[i] == ' ') ++i;
                if (i >= para.size()) break;
                size_t j = i;
                while (j < para.size() && para[j] != ' ') ++j;
                const std::string word = para.substr(i, j - i);
                const std::string candidate = line.empty() ? word : (line + " " + word);
                if (!line.empty() && ui.textWidth(candidate, size) > maxWidth) {
                    curY += step;
                    line = word;
                } else {
                    line = candidate;
                }
                i = j;
            }
            if (!line.empty()) {
                curY += step;
            }
        }
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }
    return curY;
}

float drawWrappedFittedText(UiDraw& ui, const std::string& text,
                            float x, float y, float maxWidth, float maxHeight,
                            int maxSize, int minSize, SDL_Color color,
                            float lineSpacing = 1.32f) {
    if (text.empty() || maxWidth <= 4.0f || maxHeight <= 4.0f) return y;
    int chosenSize = minSize;
    float chosenSpacing = lineSpacing;
    bool found = false;
    for (int sz = maxSize; sz >= minSize; --sz) {
        if (measureWrappedHeight(ui, text, maxWidth, sz, lineSpacing) <= maxHeight + 1.0f) {
            chosenSize = sz;
            found = true;
            break;
        }
    }
    if (!found) {
        chosenSize = minSize;
        chosenSpacing = 1.08f;
        for (float sp = lineSpacing; sp >= 1.08f; sp -= 0.08f) {
            if (measureWrappedHeight(ui, text, maxWidth, minSize, sp) <= maxHeight + 1.0f) {
                chosenSpacing = sp;
                break;
            }
        }
    }
    return ui.drawWrappedText(text, x, y, maxWidth, chosenSize, color, chosenSpacing);
}

void drawFramedTexture(UiDraw& ui, SDL_Texture* tex, int texW, int texH,
                       const SDL_FRect& box, float maxUpscale = 2.0f,
                       SDL_Color border = kSubPanelBorder) {
    drawSubPanel(ui, box, SDL_Color{8, 13, 24, 240}, border);
    if (!tex || texW <= 0 || texH <= 0 || !ui.renderer()) return;
    const float pad = 4.0f;
    const float availW = std::max(1.0f, box.w - pad * 2.0f);
    const float availH = std::max(1.0f, box.h - pad * 2.0f);
    float scale = std::min(availW / float(texW), availH / float(texH));
    if (maxUpscale > 0.0f) scale = std::min(scale, maxUpscale);
    const float dw = float(texW) * scale;
    const float dh = float(texH) * scale;
    const SDL_FRect dst{
        box.x + (box.w - dw) * 0.5f,
        box.y + (box.h - dh) * 0.5f,
        dw,
        dh
    };
    SDL_RenderTexture(ui.renderer(), tex, nullptr, &dst);
}

long long ceilNiceAxisMax(long long rawMax) {
    if (rawMax <= 4) return 4;
    if (rawMax <= 8) return 8;
    const double targetStep = double(rawMax) / 4.0;
    const double pow10 = std::pow(10.0, std::floor(std::log10(targetStep)));
    const double norm = targetStep / pow10;
    double niceNorm = 1.0;
    if (norm <= 1.0) niceNorm = 1.0;
    else if (norm <= 2.0) niceNorm = 2.0;
    else if (norm <= 2.5) niceNorm = 2.5;
    else if (norm <= 5.0) niceNorm = 5.0;
    else niceNorm = 10.0;
    const long long step = std::max(1LL, static_cast<long long>(std::ceil(niceNorm * pow10)));
    return step * 4LL;
}

// ---------- Layout Structures (identical for draw & handleClick) ----------

struct StatisticsLayout {
    SDL_FRect panel{};
    float pad = 16.0f;
    float headerH = 46.0f;
    bool compact = false;
    bool narrow = false;
    SDL_FRect thisGamePill{};
    SDL_FRect allTimePill{};
    SDL_FRect tabs[3]{};
    SDL_FRect content{};
    SDL_FRect resetBtn{};
    SDL_FRect closeBtn{};
};

StatisticsLayout makeStatisticsLayout(int viewW, int viewH) {
    StatisticsLayout l;
    l.panel = makeCardRect(860.0f, 600.0f, viewW, viewH, true);
    l.narrow = g_vm.narrow;
    l.compact = (l.panel.w < 640.0f || l.panel.h < 480.0f);
    l.pad = l.compact ? 12.0f : 20.0f;
    l.headerH = l.narrow ? 48.0f : (l.compact ? 42.0f : 52.0f);

    float tabY = l.panel.y + l.headerH + (l.compact ? 6.0f : 10.0f);
    if (l.narrow) {
        const float pillH = 38.0f;
        const float pillW = (l.panel.w - l.pad * 2.0f - 8.0f) * 0.5f;
        const float pillY = l.panel.y + l.headerH + 8.0f;
        l.thisGamePill = SDL_FRect{l.panel.x + l.pad, pillY, pillW, pillH};
        l.allTimePill = SDL_FRect{l.thisGamePill.x + pillW + 8.0f, pillY, pillW, pillH};
        tabY = pillY + pillH + 8.0f;
    } else {
        const float pillW = l.compact ? 84.0f : 104.0f;
        const float pillH = g_vm.touch ? 38.0f : (l.compact ? 24.0f : 28.0f);
        const float pillY = l.panel.y + (l.headerH - pillH) * 0.5f;
        l.allTimePill = SDL_FRect{l.panel.x + l.panel.w - l.pad - pillW, pillY, pillW, pillH};
        l.thisGamePill = SDL_FRect{l.allTimePill.x - 6.0f - pillW, pillY, pillW, pillH};
    }

    const float tabH = g_vm.touch ? 42.0f : (l.compact ? 28.0f : 34.0f);
    const float tabGap = 6.0f;
    const float tabW = (l.panel.w - l.pad * 2.0f - tabGap * 2.0f) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        l.tabs[i] = SDL_FRect{l.panel.x + l.pad + float(i) * (tabW + tabGap),
                              tabY, tabW, tabH};
    }

    const float btnH = dialogBtnH(l.compact, l.compact ? 30.0f : 36.0f);
    const float footerY = l.panel.y + l.panel.h - l.pad - btnH;
    l.resetBtn = SDL_FRect{l.panel.x + l.pad, footerY,
                           l.compact ? 142.0f : 162.0f, btnH};
    l.closeBtn = SDL_FRect{l.panel.x + l.panel.w - l.pad - (l.compact ? 104.0f : 114.0f),
                           footerY, l.compact ? 104.0f : 114.0f, btnH};

    const float contentY = tabY + tabH + (l.compact ? 8.0f : 10.0f);
    l.content = SDL_FRect{l.panel.x + l.pad, contentY,
                          l.panel.w - l.pad * 2.0f,
                          std::max(80.0f, footerY - (l.compact ? 8.0f : 12.0f) - contentY)};
    return l;
}

struct HighscoresLayout {
    SDL_FRect panel{};
    float pad = 16.0f;
    float headerH = 44.0f;
    bool compact = false;
    bool narrow = false;
    SDL_FRect allTimePill{};
    SDL_FRect thisMonthPill{};
    SDL_FRect modePills[8]{};
    int modeHandles[8]{};
    SDL_FRect noticeRect{};
    bool hasNotice = false;
    SDL_FRect tableRect{};
    SDL_FRect resetBtn{};
    SDL_FRect okBtn{};
};

HighscoresLayout makeHighscoresLayout(int viewW, int viewH, bool hasNotice) {
    HighscoresLayout l;
    l.panel = makeCardRect(840.0f, 620.0f, viewW, viewH, true);
    l.narrow = g_vm.narrow;
    l.compact = (l.panel.w < 640.0f || l.panel.h < 480.0f);
    l.pad = l.compact ? 12.0f : 20.0f;
    l.headerH = l.narrow ? 48.0f : (l.compact ? 38.0f : 48.0f);
    l.hasNotice = hasNotice;

    float filterY = l.panel.y + l.headerH + (l.compact ? 6.0f : 10.0f);
    if (l.narrow) {
        const float pillH = 38.0f;
        const float pillW = (l.panel.w - l.pad * 2.0f - 8.0f) * 0.5f;
        const float pillY = l.panel.y + l.headerH + 8.0f;
        l.allTimePill = SDL_FRect{l.panel.x + l.pad, pillY, pillW, pillH};
        l.thisMonthPill = SDL_FRect{l.allTimePill.x + pillW + 8.0f, pillY, pillW, pillH};
        filterY = pillY + pillH + 8.0f;
    } else {
        const float pillW = l.compact ? 84.0f : 104.0f;
        const float pillH = g_vm.touch ? 38.0f : (l.compact ? 24.0f : 28.0f);
        const float pillY = l.panel.y + (l.headerH - pillH) * 0.5f;
        l.thisMonthPill = SDL_FRect{l.panel.x + l.panel.w - l.pad - pillW, pillY, pillW, pillH};
        l.allTimePill = SDL_FRect{l.thisMonthPill.x - 6.0f - pillW, pillY, pillW, pillH};
    }

    const float mpH = g_vm.touch ? 36.0f : (l.compact ? 22.0f : 28.0f);
    const float mpGapX = 6.0f;
    const float mpGapY = l.compact ? 4.0f : 6.0f;
    const float mpW = (l.panel.w - l.pad * 2.0f - mpGapX * 3.0f) / 4.0f;
    for (int i = 0; i < 8; ++i) {
        const int row = i / 4;
        const int col = i % 4;
        l.modeHandles[i] = modeForMenuIndex(i);
        l.modePills[i] = SDL_FRect{
            l.panel.x + l.pad + float(col) * (mpW + mpGapX),
            filterY + float(row) * (mpH + mpGapY),
            mpW,
            mpH
        };
    }

    float curY = filterY + 2.0f * mpH + mpGapY + (l.compact ? 6.0f : 8.0f);
    if (hasNotice) {
        const float noticeH = l.compact ? 24.0f : 28.0f;
        l.noticeRect = SDL_FRect{l.panel.x + l.pad, curY, l.panel.w - l.pad * 2.0f, noticeH};
        curY += noticeH + (l.compact ? 5.0f : 8.0f);
    }

    const float btnH = dialogBtnH(l.compact, l.compact ? 28.0f : 34.0f);
    const float footerY = l.panel.y + l.panel.h - l.pad - btnH;
    l.resetBtn = SDL_FRect{l.panel.x + l.pad, footerY,
                           l.compact ? 148.0f : 164.0f, btnH};
    l.okBtn = SDL_FRect{l.panel.x + l.panel.w - l.pad - (l.compact ? 104.0f : 114.0f),
                        footerY, l.compact ? 104.0f : 114.0f, btnH};

    l.tableRect = SDL_FRect{l.panel.x + l.pad, curY,
                            l.panel.w - l.pad * 2.0f,
                            std::max(80.0f, footerY - (l.compact ? 6.0f : 10.0f) - curY)};
    return l;
}

struct NameEntryLayout {
    SDL_FRect panel{};
    float pad = 18.0f;
    float headerH = 48.0f;
    bool compact = false;
    SDL_FRect summaryBox{};
    SDL_FRect inputBox{};
    SDL_FRect skipBtn{};
    SDL_FRect saveBtn{};
};

NameEntryLayout makeNameEntryLayout(int viewW, int viewH) {
    NameEntryLayout l;
    l.panel = makeCardRect(540.0f, g_vm.touch ? 340.0f : 360.0f, viewW, viewH, false, g_vm.touch);
    l.compact = (l.panel.w < 500.0f || l.panel.h < 340.0f);
    l.pad = l.compact ? 14.0f : 22.0f;
    l.headerH = l.compact ? 46.0f : 56.0f;

    const float innerW = l.panel.w - l.pad * 2.0f;
    const float sumY = l.panel.y + l.headerH + (l.compact ? 10.0f : 16.0f);
    const float sumH = l.compact ? 68.0f : 82.0f;
    l.summaryBox = SDL_FRect{l.panel.x + l.pad, sumY, innerW, sumH};

    const float btnH = dialogBtnH(l.compact, l.compact ? 32.0f : 36.0f);
    const float footerY = l.panel.y + l.panel.h - l.pad - btnH;
    l.saveBtn = SDL_FRect{l.panel.x + l.panel.w - l.pad - 134.0f, footerY, 134.0f, btnH};
    const float skipW = g_vm.touch ? 100.0f : 96.0f;
    l.skipBtn = SDL_FRect{l.saveBtn.x - 10.0f - skipW, footerY, skipW, btnH};

    const float inputH = g_vm.touch ? 48.0f : (l.compact ? 36.0f : 42.0f);
    const float inputY = std::min(footerY - (g_vm.touch ? 14.0f : 18.0f) - inputH,
                                  sumY + sumH + (l.compact ? (g_vm.touch ? 32.0f : 34.0f) : 44.0f));
    l.inputBox = SDL_FRect{l.panel.x + l.pad, inputY, innerW, inputH};
    return l;
}

struct GameOverLayout {
    SDL_FRect panel{};
    float pad = 16.0f;
    bool compact = false;
    SDL_FRect artBox{};
    SDL_FRect modeBadge{};
    SDL_FRect statCards[4]{};
    SDL_FRect buttons[4]{};
};

GameOverLayout makeGameOverLayout(int viewW, int viewH) {
    GameOverLayout l;
    l.panel = makeCardRect(580.0f, g_vm.narrow ? 560.0f : 460.0f, viewW, viewH, false);
    l.compact = (l.panel.w < 565.0f || l.panel.h < 440.0f);
    l.pad = l.compact ? 12.0f : 20.0f;

    const float innerW = l.panel.w - l.pad * 2.0f;
    const float artH = l.compact ? 104.0f : 132.0f;
    l.artBox = SDL_FRect{l.panel.x + l.pad, l.panel.y + l.pad, innerW, artH};

    const float badgeW = std::min(innerW, 240.0f);
    const float badgeH = l.compact ? 24.0f : 26.0f;
    l.modeBadge = SDL_FRect{l.panel.x + (l.panel.w - badgeW) * 0.5f,
                            l.artBox.y + l.artBox.h + (l.compact ? 8.0f : 10.0f),
                            badgeW, badgeH};

    const float btnH = dialogBtnH(l.compact, l.compact ? 32.0f : 36.0f);
    const float btnGap = 8.0f;
    float footerTop = 0.0f;
    if (g_vm.narrow) {
        const float footerY2 = l.panel.y + l.panel.h - l.pad - btnH;
        const float footerY1 = footerY2 - btnGap - btnH;
        const float bw = (innerW - btnGap) * 0.5f;
        for (int i = 0; i < 4; ++i) {
            const int r = i / 2;
            const int c = i % 2;
            l.buttons[i] = SDL_FRect{l.panel.x + l.pad + float(c) * (bw + btnGap),
                                     r == 0 ? footerY1 : footerY2, bw, btnH};
        }
        footerTop = footerY1;
    } else {
        const float footerY = l.panel.y + l.panel.h - l.pad - btnH;
        const float btnW = (innerW - btnGap * 3.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            l.buttons[i] = SDL_FRect{l.panel.x + l.pad + float(i) * (btnW + btnGap),
                                     footerY, btnW, btnH};
        }
        footerTop = footerY;
    }

    const float statsY = l.modeBadge.y + l.modeBadge.h + (l.compact ? 8.0f : 12.0f);
    const float statsH = std::max(80.0f, footerTop - (l.compact ? 10.0f : 14.0f) - statsY);
    const float gap = l.compact ? 8.0f : 10.0f;
    const float cardW = (innerW - gap) * 0.5f;
    const float cardH = (statsH - gap) * 0.5f;
    for (int i = 0; i < 4; ++i) {
        const int r = i / 2;
        const int c = i % 2;
        l.statCards[i] = SDL_FRect{
            l.panel.x + l.pad + float(c) * (cardW + gap),
            statsY + float(r) * (cardH + gap),
            cardW,
            cardH
        };
    }
    return l;
}

struct CustomModeLayout {
    SDL_FRect panel{};
    float pad = 16.0f;
    float headerH = 48.0f;
    bool compact = false;
    bool narrow = false;
    SDL_FRect bodyRect{};
    float scrollMax = 0.0f;
    SDL_FRect presetLabel{};
    SDL_FRect presetPills[8]{};
    SDL_FRect leftCol{};
    SDL_FRect rightCol{};
    SDL_FRect ruleRow[7]{};
    SDL_FRect ruleMinus[7]{};
    SDL_FRect ruleBox[7]{};
    SDL_FRect rulePlus[7]{};
    SDL_FRect weightRow[8]{};
    SDL_FRect checkBtn[8]{};
    SDL_FRect weightMinus[8]{};
    SDL_FRect weightBox[8]{};
    SDL_FRect weightPlus[8]{};
    SDL_FRect resetBtn{};
    SDL_FRect cancelBtn{};
    SDL_FRect applyBtn{};
};

CustomModeLayout makeCustomModeLayout(int viewW, int viewH) {
    CustomModeLayout l;
    l.panel = makeCardRect(880.0f, 610.0f, viewW, viewH, true);
    l.narrow = g_vm.narrow;
    l.compact = (l.panel.w < 640.0f || l.panel.h < 480.0f);
    l.pad = l.compact ? 12.0f : 18.0f;
    l.headerH = l.narrow ? 48.0f : (l.compact ? 38.0f : 48.0f);

    const float innerW = l.panel.w - l.pad * 2.0f;
    const float presetY = l.panel.y + l.headerH + (l.compact ? 6.0f : 8.0f);
    const float pillH = g_vm.touch ? 36.0f : (l.compact ? 22.0f : 26.0f);
    const float pillGapX = l.compact ? 4.0f : 6.0f;
    float presetEndY = presetY;
    if (l.compact || l.narrow) {
        const float pillGapY = 4.0f;
        const float pillW = (innerW - pillGapX * 3.0f) / 4.0f;
        for (int i = 0; i < 8; ++i) {
            const int r = i / 4;
            const int c = i % 4;
            l.presetPills[i] = SDL_FRect{
                l.panel.x + l.pad + float(c) * (pillW + pillGapX),
                presetY + float(r) * (pillH + pillGapY),
                pillW, pillH
            };
        }
        presetEndY = presetY + pillH * 2.0f + pillGapY;
    } else {
        const float lblW = 62.0f;
        l.presetLabel = SDL_FRect{l.panel.x + l.pad, presetY, lblW, pillH};
        const float pillsX = l.panel.x + l.pad + lblW + 6.0f;
        const float pillsAvailW = innerW - lblW - 6.0f;
        const float pillW = (pillsAvailW - pillGapX * 7.0f) / 8.0f;
        for (int i = 0; i < 8; ++i) {
            l.presetPills[i] = SDL_FRect{
                pillsX + float(i) * (pillW + pillGapX),
                presetY, pillW, pillH
            };
        }
        presetEndY = presetY + pillH;
    }

    const float btnH = dialogBtnH(l.compact, l.compact ? 28.0f : 34.0f);
    const float footerY = l.panel.y + l.panel.h - l.pad - btnH;
    const float resetW = l.narrow ? 88.0f : (l.compact ? 116.0f : 142.0f);
    const float applyW = l.narrow ? 114.0f : (l.compact ? 114.0f : 138.0f);
    const float cancelW = l.narrow ? 82.0f : (l.compact ? 84.0f : 102.0f);
    l.resetBtn = SDL_FRect{l.panel.x + l.pad, footerY, resetW, btnH};
    l.applyBtn = SDL_FRect{l.panel.x + l.panel.w - l.pad - applyW, footerY, applyW, btnH};
    l.cancelBtn = SDL_FRect{l.applyBtn.x - 8.0f - cancelW, footerY, cancelW, btnH};

    const float bodyY = presetEndY + (l.compact ? 8.0f : 10.0f);
    const float bodyH = std::max(140.0f, footerY - (l.compact ? 8.0f : 10.0f) - bodyY);
    l.bodyRect = SDL_FRect{l.panel.x + l.pad, bodyY, innerW, bodyH};

    if (l.narrow) {
        const float colPad = 10.0f;
        const float colHeaderH = 34.0f;
        const float stepBtnW = 42.0f;
        const float valBoxW = 54.0f;
        const float stepGap = 4.0f;
        const float rowStep = 48.0f;
        const float rowH = 44.0f;
        const float btnStepH = 40.0f;
        const float leftH = colHeaderH + 8.0f + 7.0f * rowStep + 6.0f;
        const float rightH = colHeaderH + 8.0f + 8.0f * rowStep + 6.0f;
        const float colGapY = 12.0f;
        const float totalH = leftH + colGapY + rightH;
        l.scrollMax = std::max(0.0f, totalH - bodyH);
        const float scroll = std::clamp(g_scrollY, 0.0f, l.scrollMax);

        const float y0 = bodyY - scroll;
        l.leftCol = SDL_FRect{l.panel.x + l.pad, y0, innerW, leftH};
        l.rightCol = SDL_FRect{l.panel.x + l.pad, y0 + leftH + colGapY, innerW, rightH};

        const float rTop = l.leftCol.y + colHeaderH + 6.0f;
        for (int r = 0; r < 7; ++r) {
            const float ry = rTop + float(r) * rowStep;
            const SDL_FRect rr{l.leftCol.x + colPad, ry, innerW - colPad * 2.0f, rowH};
            l.ruleRow[r] = rr;
            const float sy = rr.y + (rr.h - btnStepH) * 0.5f;
            const float rightX = rr.x + rr.w - 4.0f;
            l.rulePlus[r] = SDL_FRect{rightX - stepBtnW, sy, stepBtnW, btnStepH};
            l.ruleBox[r] = SDL_FRect{l.rulePlus[r].x - stepGap - valBoxW, sy, valBoxW, btnStepH};
            l.ruleMinus[r] = SDL_FRect{l.ruleBox[r].x - stepGap - stepBtnW, sy, stepBtnW, btnStepH};
        }

        const float wTop = l.rightCol.y + colHeaderH + 6.0f;
        for (int r = 0; r < 8; ++r) {
            const float ry = wTop + float(r) * rowStep;
            const SDL_FRect rr{l.rightCol.x + colPad, ry, innerW - colPad * 2.0f, rowH};
            l.weightRow[r] = rr;
            const float sy = rr.y + (rr.h - btnStepH) * 0.5f;
            const float rightX = rr.x + rr.w - 4.0f;
            l.weightPlus[r] = SDL_FRect{rightX - stepBtnW, sy, stepBtnW, btnStepH};
            l.weightBox[r] = SDL_FRect{l.weightPlus[r].x - stepGap - valBoxW, sy, valBoxW, btnStepH};
            l.weightMinus[r] = SDL_FRect{l.weightBox[r].x - stepGap - stepBtnW, sy, stepBtnW, btnStepH};
            l.checkBtn[r] = SDL_FRect{rr.x + 4.0f, rr.y,
                                      std::max(40.0f, l.weightMinus[r].x - rr.x - 8.0f), rr.h};
        }
        return l;
    }

    const float colGap = l.compact ? 10.0f : 14.0f;
    const float colW = (innerW - colGap) * 0.5f;
    l.leftCol = SDL_FRect{l.panel.x + l.pad, bodyY, colW, bodyH};
    l.rightCol = SDL_FRect{l.leftCol.x + colW + colGap, bodyY, colW, bodyH};

    const float colHeaderH = l.compact ? 24.0f : 32.0f;
    const float colPad = l.compact ? 8.0f : 12.0f;
    const float rowsTop = bodyY + colHeaderH + (l.compact ? 4.0f : 6.0f);
    const float rowsH = std::max(60.0f, bodyH - colHeaderH - (l.compact ? 8.0f : 12.0f));

    const float stepBtnW = g_vm.touch ? 34.0f : (l.compact ? 22.0f : 26.0f);
    const float valBoxW = l.compact ? 44.0f : 52.0f;
    const float stepGap = 3.0f;

    const float ruleStep = rowsH / 7.0f;
    const float ruleRowH = std::min(l.compact ? 34.0f : 44.0f, ruleStep - 3.0f);
    const float ruleBtnH = std::min(ruleRowH - 4.0f, g_vm.touch ? 34.0f : (l.compact ? 22.0f : 26.0f));
    for (int r = 0; r < 7; ++r) {
        const float ry = rowsTop + float(r) * ruleStep;
        const SDL_FRect rr{l.leftCol.x + colPad, ry, l.leftCol.w - colPad * 2.0f, ruleRowH};
        l.ruleRow[r] = rr;
        const float sy = rr.y + (rr.h - ruleBtnH) * 0.5f;
        const float rightX = rr.x + rr.w - 4.0f;
        l.rulePlus[r] = SDL_FRect{rightX - stepBtnW, sy, stepBtnW, ruleBtnH};
        l.ruleBox[r] = SDL_FRect{l.rulePlus[r].x - stepGap - valBoxW, sy, valBoxW, ruleBtnH};
        l.ruleMinus[r] = SDL_FRect{l.ruleBox[r].x - stepGap - stepBtnW, sy, stepBtnW, ruleBtnH};
    }

    const float weightStep = rowsH / 8.0f;
    const float weightRowH = std::min(l.compact ? 30.0f : 40.0f, weightStep - 3.0f);
    const float weightBtnH = std::min(weightRowH - 4.0f, g_vm.touch ? 32.0f : (l.compact ? 22.0f : 25.0f));
    for (int r = 0; r < 8; ++r) {
        const float ry = rowsTop + float(r) * weightStep;
        const SDL_FRect rr{l.rightCol.x + colPad, ry, l.rightCol.w - colPad * 2.0f, weightRowH};
        l.weightRow[r] = rr;
        const float sy = rr.y + (rr.h - weightBtnH) * 0.5f;
        const float rightX = rr.x + rr.w - 4.0f;
        l.weightPlus[r] = SDL_FRect{rightX - stepBtnW, sy, stepBtnW, weightBtnH};
        l.weightBox[r] = SDL_FRect{l.weightPlus[r].x - stepGap - valBoxW, sy, valBoxW, weightBtnH};
        l.weightMinus[r] = SDL_FRect{l.weightBox[r].x - stepGap - stepBtnW, sy, stepBtnW, weightBtnH};
        l.checkBtn[r] = SDL_FRect{rr.x + 4.0f, rr.y,
                                  std::max(40.0f, l.weightMinus[r].x - rr.x - 10.0f), rr.h};
    }
    return l;
}

struct TutorialLayout {
    SDL_FRect panel{};
    float pad = 16.0f;
    float headerH = 46.0f;
    bool compact = false;
    SDL_FRect pageBadge{};
    SDL_FRect artBox{};
    SDL_FRect textBox{};
    SDL_FRect closeBtn{};
    SDL_FRect backBtn{};
    SDL_FRect nextBtn{};
    SDL_FRect startBtn{};
};

TutorialLayout makeTutorialLayout(int viewW, int viewH) {
    TutorialLayout l;
    l.panel = makeCardRect(860.0f, 560.0f, viewW, viewH, true);
    l.compact = (l.panel.w < 640.0f || l.panel.h < 480.0f);
    l.pad = l.compact ? 12.0f : 20.0f;
    l.headerH = g_vm.narrow ? 48.0f : (l.compact ? 40.0f : 50.0f);

    const float badgeW = l.compact ? 86.0f : 102.0f;
    const float badgeH = l.compact ? 24.0f : 28.0f;
    l.pageBadge = SDL_FRect{l.panel.x + l.panel.w - l.pad - badgeW,
                            l.panel.y + (l.headerH - badgeH) * 0.5f,
                            badgeW, badgeH};

    const float btnH = dialogBtnH(l.compact, l.compact ? 30.0f : 36.0f);
    const float innerW = l.panel.w - l.pad * 2.0f;
    float footerTop = 0.0f;
    if (g_vm.narrow) {
        const float gap = 8.0f;
        const float y2 = l.panel.y + l.panel.h - l.pad - btnH;
        const float y1 = y2 - gap - btnH;
        const float halfW = (innerW - gap) * 0.5f;
        l.backBtn = SDL_FRect{l.panel.x + l.pad, y1, halfW, btnH};
        l.nextBtn = SDL_FRect{l.backBtn.x + halfW + gap, y1, halfW, btnH};
        l.closeBtn = SDL_FRect{l.panel.x + l.pad, y2, halfW * 0.85f, btnH};
        l.startBtn = SDL_FRect{l.closeBtn.x + l.closeBtn.w + gap, y2, innerW - l.closeBtn.w - gap, btnH};
        footerTop = y1;
    } else {
        const float footerY = l.panel.y + l.panel.h - l.pad - btnH;
        l.closeBtn = SDL_FRect{l.panel.x + l.pad, footerY,
                               l.compact ? 74.0f : 92.0f, btnH};

        const float startW = l.compact ? 132.0f : 158.0f;
        const float nextW = l.compact ? 72.0f : 90.0f;
        const float backW = l.compact ? 80.0f : 98.0f;
        const float gap = l.compact ? 6.0f : 8.0f;
        l.startBtn = SDL_FRect{l.panel.x + l.panel.w - l.pad - startW, footerY, startW, btnH};
        l.nextBtn = SDL_FRect{l.startBtn.x - gap - nextW, footerY, nextW, btnH};
        l.backBtn = SDL_FRect{l.nextBtn.x - gap - backW, footerY, backW, btnH};
        footerTop = footerY;
    }

    const float bodyY = l.panel.y + l.headerH + (l.compact ? 10.0f : 14.0f);
    const float bodyH = std::max(140.0f, footerTop - (l.compact ? 10.0f : 14.0f) - bodyY);
    const float splitGap = l.compact ? 12.0f : 18.0f;
    if (g_vm.narrow) {
        const float artH = std::floor((bodyH - splitGap) * 0.44f);
        l.artBox = SDL_FRect{l.panel.x + l.pad, bodyY, innerW, artH};
        l.textBox = SDL_FRect{l.panel.x + l.pad, bodyY + artH + splitGap,
                              innerW, bodyH - artH - splitGap};
    } else {
        const float artW = std::floor((innerW - splitGap) * (l.compact ? 0.50f : 0.54f));
        l.artBox = SDL_FRect{l.panel.x + l.pad, bodyY, artW, bodyH};
        l.textBox = SDL_FRect{l.artBox.x + artW + splitGap, bodyY,
                              innerW - artW - splitGap, bodyH};
    }
    return l;
}

struct HintLayout {
    SDL_FRect panel{};
    float pad = 16.0f;
    float headerH = 44.0f;
    bool compact = false;
    SDL_FRect badge{};
    SDL_FRect artBox{};
    SDL_FRect textBox{};
    SDL_FRect checkbox{};
    SDL_FRect okBtn{};
};

HintLayout makeHintLayout(int viewW, int viewH, bool hasImage) {
    HintLayout l;
    l.panel = makeCardRect(580.0f, g_vm.narrow ? 480.0f : 360.0f, viewW, viewH, false);
    l.compact = (l.panel.w < 540.0f || l.panel.h < 340.0f);
    l.pad = l.compact ? 12.0f : 20.0f;
    l.headerH = l.compact ? 44.0f : 50.0f;

    const float badgeW = l.compact ? 54.0f : 64.0f;
    const float badgeH = l.compact ? 22.0f : 24.0f;
    l.badge = SDL_FRect{l.panel.x + l.pad,
                        l.panel.y + (l.headerH - badgeH) * 0.5f,
                        badgeW, badgeH};

    const float btnH = dialogBtnH(l.compact, l.compact ? 30.0f : 34.0f);
    const float footerY = l.panel.y + l.panel.h - l.pad - btnH;
    const float okW = g_vm.touch ? 110.0f : (l.compact ? 94.0f : 110.0f);
    l.okBtn = SDL_FRect{l.panel.x + l.panel.w - l.pad - okW, footerY, okW, btnH};
    l.checkbox = SDL_FRect{l.panel.x + l.pad, footerY,
                           std::max(140.0f, l.okBtn.x - l.panel.x - l.pad - 10.0f), btnH};

    const float bodyY = l.panel.y + l.headerH + (l.compact ? 12.0f : 16.0f);
    const float bodyH = std::max(80.0f, footerY - (l.compact ? 12.0f : 16.0f) - bodyY);
    const float innerW = l.panel.w - l.pad * 2.0f;

    if (hasImage && g_vm.narrow) {
        const float artH = std::min(132.0f, bodyH * 0.38f);
        const float artW = std::min(innerW, artH * 1.35f);
        l.artBox = SDL_FRect{l.panel.x + (l.panel.w - artW) * 0.5f, bodyY, artW, artH};
        const float gap = 10.0f;
        l.textBox = SDL_FRect{l.panel.x + l.pad, bodyY + artH + gap,
                              innerW, std::max(60.0f, bodyH - artH - gap)};
    } else if (hasImage) {
        const float artW = l.compact ? 132.0f : 156.0f;
        const float artH = std::min(bodyH, l.compact ? 126.0f : 156.0f);
        l.artBox = SDL_FRect{l.panel.x + l.pad, bodyY + (bodyH - artH) * 0.5f, artW, artH};
        const float gap = l.compact ? 12.0f : 16.0f;
        l.textBox = SDL_FRect{l.artBox.x + artW + gap, bodyY,
                              innerW - artW - gap, bodyH};
    } else {
        l.textBox = SDL_FRect{l.panel.x + l.pad, bodyY, innerW, bodyH};
    }
    return l;
}

struct ConfirmLayout {
    SDL_FRect panel{};
    float pad = 18.0f;
    float headerH = 46.0f;
    bool compact = false;
    bool singleButton = false;
    SDL_FRect bodyBox{};
    SDL_FRect okBtn{};
    SDL_FRect cancelBtn{};
};

ConfirmLayout makeConfirmLayout(int viewW, int viewH, ConfirmKind kind) {
    ConfirmLayout l;
    l.panel = makeCardRect(480.0f, g_vm.touch ? 260.0f : 240.0f, viewW, viewH, false);
    l.compact = (l.panel.w < 460.0f || l.panel.h < 240.0f);
    l.pad = l.compact ? 14.0f : 20.0f;
    l.headerH = l.compact ? 42.0f : 48.0f;
    l.singleButton = (kind == ConfirmKind::ResumeNotice);

    const float btnH = dialogBtnH(l.compact, l.compact ? 30.0f : 34.0f);
    const float footerY = l.panel.y + l.panel.h - l.pad - btnH;
    if (l.singleButton) {
        const float okW = 116.0f;
        l.okBtn = SDL_FRect{l.panel.x + l.panel.w - l.pad - okW, footerY, okW, btnH};
    } else {
        const float okW = l.compact ? 124.0f : 132.0f;
        const float cancelW = l.compact ? 98.0f : 108.0f;
        l.okBtn = SDL_FRect{l.panel.x + l.panel.w - l.pad - okW, footerY, okW, btnH};
        l.cancelBtn = SDL_FRect{l.okBtn.x - 10.0f - cancelW, footerY, cancelW, btnH};
    }

    const float bodyY = l.panel.y + l.headerH + (l.compact ? 12.0f : 16.0f);
    l.bodyBox = SDL_FRect{l.panel.x + l.pad, bodyY, l.panel.w - l.pad * 2.0f,
                          std::max(50.0f, footerY - 12.0f - bodyY)};
    return l;
}

struct SimpleCloseLayout {
    SDL_FRect panel{};
    float pad = 16.0f;
    float headerH = 46.0f;
    bool compact = false;
    bool narrow = false;
    SDL_FRect body{};
    SDL_FRect closeBtn{};
};

SimpleCloseLayout makeSimpleCloseLayout(float desiredW, float desiredH,
                                          int viewW, int viewH) {
    SimpleCloseLayout l;
    l.panel = makeCardRect(desiredW, desiredH, viewW, viewH, desiredH >= 480.0f);
    l.narrow = g_vm.narrow;
    l.compact = (l.panel.w < 640.0f || l.panel.h < 480.0f);
    l.pad = l.compact ? 12.0f : 20.0f;
    l.headerH = l.narrow ? 48.0f : (l.compact ? 40.0f : 50.0f);

    const float btnH = dialogBtnH(l.compact, l.compact ? 30.0f : 36.0f);
    const float btnW = l.compact ? 104.0f : 116.0f;
    const float footerY = l.panel.y + l.panel.h - l.pad - btnH;
    l.closeBtn = SDL_FRect{l.panel.x + l.panel.w - l.pad - btnW, footerY, btnW, btnH};

    const float bodyY = l.panel.y + l.headerH + (l.compact ? 10.0f : 14.0f);
    l.body = SDL_FRect{l.panel.x + l.pad, bodyY, l.panel.w - l.pad * 2.0f,
                       std::max(80.0f, footerY - (l.compact ? 8.0f : 12.0f) - bodyY)};
    return l;
}

// ---------- Per-Screen Renderers ----------

void drawStatisticsChart(UiDraw& ui, const SDL_FRect& area, bool comboChart,
                         bool allTime, const DialogViewData& data) {
    drawSubPanel(ui, area);
    SDL_Renderer* ren = ui.renderer();
    if (!ren) return;

    const bool compact = (area.w < 600.0f || area.h < 330.0f);
    const int titleSz = compact ? 13 : 16;
    const int axisSz = compact ? 10 : 12;
    const int valSz = compact ? 10 : 12;

    const std::string chartTitle = comboChart ? "Combos" : "Lengths of Dissolved Rows";
    ui.drawText(chartTitle, area.x + area.w * 0.5f, area.y + (compact ? 6.0f : 10.0f),
                titleSz, kTitleColor, 1);

    struct BarItem {
        std::string label;
        long long count = 0;
        SDL_Color color{};
    };
    std::vector<BarItem> bars;

    if (!comboChart) {
        static const SDL_Color kLenColors[6] = {
            {70, 188, 236, 255}, // 4
            {66, 146, 245, 255}, // 5
            {72, 202, 120, 255}, // 6
            {242, 198, 66, 255}, // 7
            {245, 134, 62, 255}, // 8
            {230, 82, 126, 255}, // 9
        };
        std::array<long long, Game::N + 1> hist{};
        int minLen = 5;
        if (allTime) {
            if (data.allTime) hist = data.allTime->rowLengthHist;
            if (hist[4] > 0) minLen = 4;
        } else if (data.game) {
            const auto& src = data.game->rowLengthHistogram();
            for (size_t i = 0; i < hist.size(); ++i) hist[i] = src[i];
            minLen = std::clamp(data.game->level().minimumRowSize, 4, Game::N);
        }
        for (int len = minLen; len <= Game::N; ++len) {
            bars.push_back({std::to_string(len) + " Balls", hist[size_t(len)],
                            kLenColors[std::clamp(len - 4, 0, 5)]});
        }
    } else {
        static const SDL_Color kComboColors[6] = {
            {76, 166, 246, 255},  // 2x
            {78, 205, 172, 255},  // 3x
            {168, 214, 84, 255},  // 4x
            {245, 196, 68, 255},  // 5x
            {246, 132, 74, 255},  // 6x
            {234, 82, 134, 255},  // 7x+
        };
        std::array<long long, 33> hist{};
        if (allTime) {
            if (data.allTime) hist = data.allTime->comboHist;
        } else if (data.game) {
            const auto& src = data.game->comboHistogram();
            for (size_t i = 0; i < hist.size(); ++i) hist[i] = src[i];
        }
        int highestNonZero = 0;
        for (int c = 2; c < int(hist.size()); ++c) {
            if (hist[size_t(c)] > 0) highestNonZero = c;
        }
        const int maxShown = std::max(5, highestNonZero);
        if (maxShown <= 10) {
            for (int c = 2; c <= maxShown; ++c) {
                bars.push_back({std::to_string(c) + " x", hist[size_t(c)],
                                kComboColors[std::clamp(c - 2, 0, 5)]});
            }
        } else {
            for (int c = 2; c <= 7; ++c) {
                bars.push_back({std::to_string(c) + " x", hist[size_t(c)],
                                kComboColors[std::clamp(c - 2, 0, 5)]});
            }
            for (int c = 8; c <= maxShown; ++c) {
                if (hist[size_t(c)] > 0) {
                    if (bars.size() < 10) {
                        bars.push_back({std::to_string(c) + " x", hist[size_t(c)],
                                        kComboColors[5]});
                    } else {
                        long long tailSum = 0;
                        for (int tc = c; tc <= maxShown; ++tc) tailSum += hist[size_t(tc)];
                        const bool hasHigher = (c < maxShown && tailSum > hist[size_t(c)]);
                        bars.push_back({std::to_string(c) + (hasHigher ? " x+" : " x"),
                                        tailSum, kComboColors[5]});
                        break;
                    }
                }
            }
        }
    }

    long long maxCount = 0;
    long long total = 0;
    for (const BarItem& b : bars) {
        maxCount = std::max(maxCount, b.count);
        total += b.count;
    }
    const long long yMax = ceilNiceAxisMax(maxCount);

    const float titleBlock = compact ? 26.0f : 34.0f;
    const float leftMargin = compact ? 42.0f : 56.0f;
    const float rightMargin = compact ? 14.0f : 22.0f;
    const float topPad = compact ? 22.0f : 28.0f;
    const float bottomPad = compact ? 38.0f : 48.0f;

    const SDL_FRect plot{
        area.x + leftMargin,
        area.y + titleBlock + topPad,
        std::max(40.0f, area.w - leftMargin - rightMargin),
        std::max(40.0f, area.h - titleBlock - topPad - bottomPad)
    };

    // Plot backdrop & Y-axis grid lines
    SDL_SetRenderDrawColor(ren, 9, 15, 26, 210);
    SDL_RenderFillRect(ren, &plot);

    for (int step = 0; step <= 4; ++step) {
        const float frac = float(step) / 4.0f;
        const float y = plot.y + plot.h * (1.0f - frac);
        const long long tickVal = (yMax / 4) * step;
        if (step > 0 && step < 4) {
            ui.drawHLine(plot.x, plot.x + plot.w, y, SDL_Color{52, 76, 108, 120}, 1.0f);
        } else {
            ui.drawHLine(plot.x, plot.x + plot.w, y, SDL_Color{82, 118, 162, 190}, 1.0f);
        }
        const float lh = ui.lineHeight(axisSz);
        drawFittedText(ui, std::to_string(tickVal), plot.x - 8.0f, y - lh * 0.5f,
                       std::max(12.0f, leftMargin - 10.0f), axisSz, 7, kMutedColor, 2);
    }
    ui.drawVLine(plot.x, plot.y, plot.y + plot.h, SDL_Color{82, 118, 162, 190}, 1.0f);

    if (!bars.empty()) {
        const float slotW = plot.w / float(bars.size());
        const float barW = std::min(compact ? 42.0f : 58.0f, std::max(10.0f, slotW * 0.54f));
        for (size_t i = 0; i < bars.size(); ++i) {
            const BarItem& b = bars[i];
            const float cx = plot.x + slotW * (float(i) + 0.5f);
            const float bx = cx - barW * 0.5f;

            if (b.count > 0) {
                const float ratio = std::min(1.0f, float(b.count) / float(yMax));
                const float bh = std::max(2.0f, plot.h * ratio);
                const float by = plot.y + plot.h - bh;

                const SDL_Color topCol{
                    Uint8(std::min(255, int(b.color.r) + 26)),
                    Uint8(std::min(255, int(b.color.g) + 26)),
                    Uint8(std::min(255, int(b.color.b) + 26)),
                    255
                };
                const SDL_Color botCol{
                    Uint8(b.color.r * 2 / 3),
                    Uint8(b.color.g * 2 / 3),
                    Uint8(b.color.b * 2 / 3),
                    255
                };
                const SDL_FRect barRect = ui.snapRect(SDL_FRect{bx, by, barW, bh});
                ui.drawGradientRect(barRect.x, barRect.y, barRect.w, barRect.h, topCol, botCol);
                ui.strokeRect(barRect, SDL_Color{235, 245, 255, 110}, 1.0f);

                const std::string valStr = std::to_string(b.count);
                const float vLh = ui.lineHeight(valSz);
                drawFittedText(ui, valStr, cx, by - vLh - 2.0f, slotW - 4.0f,
                               valSz, 8, kTitleColor, 1);
            } else {
                const SDL_FRect stub{bx, plot.y + plot.h - 2.0f, barW, 2.0f};
                SDL_SetRenderDrawColor(ren, 56, 78, 108, 150);
                SDL_RenderFillRect(ren, &stub);
                const float vLh = ui.lineHeight(valSz);
                drawFittedText(ui, "0", cx, plot.y + plot.h - vLh - 4.0f, slotW - 4.0f,
                               std::max(8, valSz - 1), 8, kMutedColor, 1);
            }

            drawFittedText(ui, b.label, cx, plot.y + plot.h + 5.0f,
                           slotW - 4.0f, axisSz, 8, kBodyColor, 1);
        }
    }

    const int captionSz = compact ? 9 : 11;
    ui.drawText(comboChart ? "Combo Multiplier" : "Row Length",
                plot.x + plot.w * 0.5f,
                area.y + area.h - ui.lineHeight(captionSz) - 4.0f,
                captionSz, kMutedColor, 1);

    if (total == 0) {
        const std::string emptyMsg = comboChart
            ? "No combos (2 x+) recorded yet."
            : "No dissolved rows recorded yet.";
        const float badgeW = std::min(plot.w - 16.0f, compact ? 250.0f : 290.0f);
        const float badgeH = compact ? 24.0f : 28.0f;
        const SDL_FRect msgBox{
            plot.x + (plot.w - badgeW) * 0.5f,
            plot.y + (plot.h - badgeH) * 0.35f,
            badgeW, badgeH
        };
        drawFittedBadge(ui, msgBox, emptyMsg, compact ? 11 : 12, 8,
                        SDL_Color{18, 30, 50, 235},
                        SDL_Color{76, 122, 182, 200}, kSubtitleColor);
    }
}

void drawStatisticsScreen(UiDraw& ui, int viewW, int viewH,
                          float mx, float my, const DialogViewData& data,
                          int statsTab, bool statsAllTime) {
    const StatisticsLayout l = makeStatisticsLayout(viewW, viewH);
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h);

    const float rightReserved = l.narrow ? 0.0f : ((l.panel.x + l.panel.w - l.thisGamePill.x) + 12.0f);
    drawHeaderBand(ui, l.panel, l.headerH, "Game Statistics",
                   l.compact ? 16 : 20, {}, 11, rightReserved, l.pad);

    const int pillSz = l.compact ? 11 : 12;
    ui.drawModernButton(l.thisGamePill, "This Game", pillSz,
                        pointInRect(mx, my, l.thisGamePill), !statsAllTime);
    ui.drawModernButton(l.allTimePill, "All-Time", pillSz,
                        pointInRect(mx, my, l.allTimePill), statsAllTime);

    static const char* kTabLabels[3] = {"Overview", "Row Lengths", "Combos"};
    const int tabSz = l.compact ? 11 : 13;
    for (int i = 0; i < 3; ++i) {
        ui.drawModernTab(l.tabs[i], kTabLabels[i], tabSz,
                         statsTab == i, pointInRect(mx, my, l.tabs[i]));
    }

    if (statsTab == 0) {
        const float gap = l.compact ? 10.0f : 14.0f;
        SDL_FRect leftCard{};
        SDL_FRect rightCard{};
        if (l.narrow) {
            const float topH = std::floor((l.content.h - gap) * 0.54f);
            leftCard = SDL_FRect{l.content.x, l.content.y, l.content.w, topH};
            rightCard = SDL_FRect{l.content.x, l.content.y + topH + gap,
                                  l.content.w, l.content.h - topH - gap};
        } else {
            const float colW = (l.content.w - gap) * 0.5f;
            leftCard = SDL_FRect{l.content.x, l.content.y, colW, l.content.h};
            rightCard = SDL_FRect{l.content.x + colW + gap, l.content.y, colW, l.content.h};
        }
        drawSubPanel(ui, leftCard);
        drawSubPanel(ui, rightCard);

        long long highestMove = 0;
        long long longestRow = 0;
        long long bestCombo = 0;
        long long rows = 0;
        long long balls = 0;
        long long moves = 0;
        long long points = 0;
        long long games = 0;

        if (statsAllTime) {
            if (data.allTime) {
                highestMove = data.allTime->highestMove;
                longestRow = data.allTime->longestRow;
                bestCombo = data.allTime->bestCombo;
                rows = data.allTime->rows;
                balls = data.allTime->balls;
                moves = data.allTime->moves;
                points = data.allTime->points;
                games = data.allTime->games;
            }
        } else if (data.game) {
            highestMove = data.game->highestMoveScore();
            longestRow = data.game->longestRow();
            bestCombo = data.game->bestCombo();
            rows = data.game->totalRows();
            balls = data.game->totalBalls();
            moves = data.game->moves();
            points = data.game->score();
        }

        auto avg = [](long long num, long long den) {
            return den > 0 ? double(num) / double(den) : 0.0;
        };

        struct MetricRow {
            std::string label;
            std::string value;
            SDL_Color valColor;
        };
        const std::vector<MetricRow> leftRows = {
            {"Highest-Scoring Move", std::to_string(highestMove) + " pts", kGoldColor},
            {"Longest Row Length", std::to_string(longestRow) + " Balls", kAccentColor},
            {"Biggest Combo", bestCombo > 0 ? (std::to_string(bestCombo) + " x") : "0", kGoldColor},
            {"Avg Row Length", formatDouble1(avg(balls, rows)) + " Balls", kBodyColor},
            {"Avg Points / Row", formatDouble1(avg(points, rows)) + " pts", kBodyColor},
            {"Avg Points / Move", formatDouble1(avg(points, moves)) + " pts", kBodyColor},
        };
        std::vector<MetricRow> rightRows = {
            {"Total Points Scored", std::to_string(points) + " pts", kGoldColor},
            {"Total Rows Built", std::to_string(rows) + " Rows", kAccentColor},
            {"Total Balls Dissolved", std::to_string(balls) + " Balls", kBodyColor},
            {"Total Moves Made", std::to_string(moves) + " Moves", kBodyColor},
        };
        if (statsAllTime) {
            rightRows.push_back({"Games Recorded", std::to_string(games), kAccentColor});
        } else {
            rightRows.push_back({"Active Mode", resolveModeName(data, data.selectedLevel), kAccentColor});
        }

        auto drawColumn = [&](const SDL_FRect& card, const std::string& heading,
                              const std::vector<MetricRow>& items) {
            const float cPad = l.compact ? 10.0f : 16.0f;
            const int headSz = l.compact ? 12 : 14;
            const int rowSz = l.compact ? 11 : 13;
            ui.drawText(heading, card.x + cPad, card.y + (l.compact ? 8.0f : 12.0f),
                        headSz, kAccentColor);
            const float headH = l.compact ? 26.0f : 34.0f;
            ui.drawHLine(card.x + cPad, card.x + card.w - cPad, card.y + headH,
                         SDL_Color{kDividerColor.r, kDividerColor.g, kDividerColor.b, 110}, 1.0f);
            const float listTop = card.y + headH + 6.0f;
            const float availH = std::max(40.0f, card.y + card.h - 8.0f - listTop);
            const float rowStep = availH / 6.0f;
            const float rowH = std::min(l.compact ? 32.0f : 42.0f, rowStep - 3.0f);
            for (size_t i = 0; i < items.size(); ++i) {
                const SDL_FRect rr{card.x + cPad, listTop + float(i) * rowStep,
                                   card.w - cPad * 2.0f, rowH};
                if (SDL_Renderer* ren = ui.renderer()) {
                    SDL_SetRenderDrawColor(ren, i % 2 == 0 ? 20 : 15, i % 2 == 0 ? 32 : 24,
                                           i % 2 == 0 ? 52 : 40, 170);
                    SDL_RenderFillRect(ren, &rr);
                }
                const float ty = rr.y + (rr.h - ui.lineHeight(rowSz)) * 0.5f;
                const float valMaxW = rr.w * 0.42f;
                const float lblMaxW = rr.w - valMaxW - 12.0f;
                drawFittedText(ui, items[i].label, rr.x + 8.0f, ty,
                               lblMaxW, rowSz, 8, kBodyColor, 0);
                drawFittedText(ui, items[i].value, rr.x + rr.w - 8.0f, ty,
                               valMaxW, rowSz, 8, items[i].valColor, 2);
            }
        };
        drawColumn(leftCard, "Records & Averages", leftRows);
        drawColumn(rightCard, "Cumulative Totals", rightRows);
    } else {
        drawStatisticsChart(ui, l.content, statsTab == 2, statsAllTime, data);
    }

    const int btnSz = l.compact ? 11 : 13;
    ui.drawModernButton(l.resetBtn, "Reset Statistics", btnSz,
                        pointInRect(mx, my, l.resetBtn), false, true);
    ui.drawModernButton(l.closeBtn, "Close", btnSz,
                        pointInRect(mx, my, l.closeBtn), true);
}

void drawHighscoresScreen(UiDraw& ui, int viewW, int viewH,
                          float mx, float my, const DialogViewData& data) {
    const HighscoresLayout l = makeHighscoresLayout(viewW, viewH, !data.highscoreNotice.empty());
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h);

    const float rightReserved = l.narrow ? 0.0f : ((l.panel.x + l.panel.w - l.allTimePill.x) + 12.0f);
    drawHeaderBand(ui, l.panel, l.headerH, "Highscores",
                   l.compact ? 16 : 20, {}, 11, rightReserved, l.pad);

    const int topPillSz = l.compact ? 11 : 12;
    ui.drawModernButton(l.allTimePill, "All-Time", topPillSz,
                        pointInRect(mx, my, l.allTimePill), !data.highscoreThisMonth);
    ui.drawModernButton(l.thisMonthPill, "This Month", topPillSz,
                        pointInRect(mx, my, l.thisMonthPill), data.highscoreThisMonth);

    static const char* kShortModeNames[8] = {
        "Kids", "Easy", "Regular", "Regular Lite",
        "Difficult", "Pro", "Custom", "Time Based"
    };
    const int modePillSz = l.compact ? 10 : 12;
    for (int i = 0; i < 8; ++i) {
        const bool active = (data.highscoreMode == l.modeHandles[i]);
        ui.drawModernButton(l.modePills[i], kShortModeNames[i], modePillSz,
                            pointInRect(mx, my, l.modePills[i]), active);
    }

    if (l.hasNotice) {
        drawFittedBadge(ui, l.noticeRect, data.highscoreNotice, l.compact ? 11 : 12, 8,
                        SDL_Color{32, 66, 114, 225},
                        SDL_Color{104, 178, 245, 235}, kTitleColor);
    }

    // Top-10 ranked table
    drawSubPanel(ui, l.tableRect);
    SDL_Renderer* ren = ui.renderer();
    const float tblHdrH = l.compact ? 22.0f : 30.0f;
    const SDL_FRect hdrRect{l.tableRect.x + 1.0f, l.tableRect.y + 1.0f,
                          l.tableRect.w - 2.0f, tblHdrH};
    ui.drawGradientRect(hdrRect.x, hdrRect.y, hdrRect.w, hdrRect.h,
                        SDL_Color{34, 54, 86, 240}, SDL_Color{22, 36, 60, 240});
    ui.drawHLine(l.tableRect.x, l.tableRect.x + l.tableRect.w, l.tableRect.y + tblHdrH,
                 SDL_Color{kDividerColor.r, kDividerColor.g, kDividerColor.b, 190}, 1.0f);

    const float colRankX = l.tableRect.x + 10.0f;
    const float colRankW = l.tableRect.w * 0.11f;
    const float colPlayerX = colRankX + colRankW;
    const float colPlayerW = l.tableRect.w * 0.44f;
    const float colScoreRight = l.tableRect.x + l.tableRect.w * 0.76f;
    const float colScoreW = l.tableRect.w * 0.18f;
    const float colDateRight = l.tableRect.x + l.tableRect.w - 12.0f;
    const float colDateW = l.tableRect.w * 0.22f;

    const int tblHdrSz = l.compact ? 10 : 12;
    const float hdrTy = hdrRect.y + (hdrRect.h - ui.lineHeight(tblHdrSz)) * 0.5f;
    ui.drawText("Rank", colRankX, hdrTy, tblHdrSz, kSubtitleColor);
    ui.drawText("Player", colPlayerX, hdrTy, tblHdrSz, kSubtitleColor);
    ui.drawText("Score", colScoreRight, hdrTy, tblHdrSz, kSubtitleColor, 2);
    ui.drawText("Date", colDateRight, hdrTy, tblHdrSz, kSubtitleColor, 2);

    std::vector<const HighscoreEntry*> entries;
    if (data.highscores) {
        auto it = data.highscores->find(data.highscoreMode);
        if (it != data.highscores->end()) {
            const std::string month = currentMonthString();
            for (const HighscoreEntry& e : it->second) {
                if (data.highscoreThisMonth && e.date.rfind(month, 0) != 0) continue;
                entries.push_back(&e);
                if (entries.size() >= 10) break;
            }
        }
    }

    const float rowsAreaH = std::max(40.0f, l.tableRect.h - tblHdrH - 2.0f);
    const float rowH = rowsAreaH / 10.0f;
    const int rowSz = l.compact ? 10 : 13;
    bool highlightedPending = false;

    for (int i = 0; i < 10; ++i) {
        const SDL_FRect rr{l.tableRect.x + 1.0f,
                           l.tableRect.y + tblHdrH + 1.0f + float(i) * rowH,
                           l.tableRect.w - 2.0f,
                           rowH};
        bool isHighlighted = false;
        if (i < int(entries.size()) && !highlightedPending && data.pendingScore > 0 &&
            data.highscoreMode == data.pendingMode && !data.highscoreThisMonth) {
            if (data.pendingRank >= 0) {
                if (i == data.pendingRank) {
                    isHighlighted = true;
                    highlightedPending = true;
                }
            } else if (entries[size_t(i)]->score == data.pendingScore) {
                isHighlighted = true;
                highlightedPending = true;
            }
        }
        if (ren) {
            if (isHighlighted) {
                SDL_SetRenderDrawColor(ren, 42, 92, 162, 165);
            } else {
                SDL_SetRenderDrawColor(ren, i % 2 == 0 ? 18 : 13,
                                       i % 2 == 0 ? 28 : 21,
                                       i % 2 == 0 ? 46 : 36, 175);
            }
            SDL_RenderFillRect(ren, &rr);
            if (isHighlighted) {
                ui.strokeRect(rr, SDL_Color{118, 198, 255, 220}, 1.0f);
            }
        }

        if (i < int(entries.size())) {
            const HighscoreEntry& e = *entries[size_t(i)];
            const float ty = rr.y + (rr.h - ui.lineHeight(rowSz)) * 0.5f;
            SDL_Color rankCol = kMutedColor;
            if (i == 0) rankCol = kGoldColor;
            else if (i == 1) rankCol = SDL_Color{212, 224, 238, 255};
            else if (i == 2) rankCol = SDL_Color{224, 156, 98, 255};

            ui.drawText("#" + std::to_string(i + 1), colRankX, ty, rowSz, rankCol);
            drawFittedText(ui, e.name.empty() ? "Player" : e.name,
                           colPlayerX, ty, colPlayerW - 8.0f, rowSz, 8,
                           isHighlighted ? kTitleColor : kBodyColor);
            drawFittedText(ui, std::to_string(e.score),
                           colScoreRight, ty, colScoreW, rowSz, 8,
                           i == 0 || isHighlighted ? kGoldColor : kAccentColor, 2);
            drawFittedText(ui, e.date.empty() ? "-" : e.date,
                           colDateRight, ty, colDateW, rowSz, 8, kMutedColor, 2);
        }
    }

    if (entries.empty()) {
        const std::string emptyMsg = data.highscoreThisMonth
            ? "No highscores recorded for this mode this month."
            : "No highscores recorded for this mode yet.";
        const float msgW = std::min(l.tableRect.w - 24.0f, l.compact ? 290.0f : 360.0f);
        const float msgH = l.compact ? 26.0f : 32.0f;
        const SDL_FRect msgBox{
            l.tableRect.x + (l.tableRect.w - msgW) * 0.5f,
            l.tableRect.y + tblHdrH + (rowsAreaH - msgH) * 0.45f,
            msgW, msgH
        };
        ui.drawModernBadge(msgBox, emptyMsg, l.compact ? 10 : 12,
                           SDL_Color{18, 30, 50, 238},
                           SDL_Color{76, 122, 182, 200}, kSubtitleColor);
    }

    const int btnSz = l.compact ? 11 : 13;
    ui.drawModernButton(l.resetBtn, "Reset Highscores", btnSz,
                        pointInRect(mx, my, l.resetBtn), false, true);
    ui.drawModernButton(l.okBtn, "OK", btnSz,
                        pointInRect(mx, my, l.okBtn), true);
}

void drawNameEntryScreen(UiDraw& ui, int viewW, int viewH,
                         float mx, float my, const DialogViewData& data,
                         const std::string& nameInput) {
    const NameEntryLayout l = makeNameEntryLayout(viewW, viewH);
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h,
                     SDL_Color{218, 178, 86, 235});

    drawHeaderBand(ui, l.panel, l.headerH, "Well Done!",
                   l.compact ? 17 : 20,
                   "Congratulations! You have achieved a new highscore!",
                   l.compact ? 10 : 12, 0.0f, l.pad);

    drawSubPanel(ui, l.summaryBox, SDL_Color{15, 25, 42, 235},
                 SDL_Color{96, 146, 208, 190});
    const float halfW = l.summaryBox.w * 0.5f;
    const int lblSz = l.compact ? 10 : 11;
    const int valSz = l.compact ? 17 : 22;
    const float topY = l.summaryBox.y + (l.compact ? 8.0f : 12.0f);
    const float valY = topY + ui.lineHeight(lblSz) + 4.0f;

    ui.drawText("GAME MODE", l.summaryBox.x + halfW * 0.5f, topY, lblSz, kSubtitleColor, 1);
    drawFittedText(ui, resolveModeName(data, data.pendingMode),
                   l.summaryBox.x + halfW * 0.5f, valY, halfW - 18.0f,
                   valSz, 11, kAccentColor, 1);

    ui.drawVLine(l.summaryBox.x + halfW, l.summaryBox.y + 10.0f,
                 l.summaryBox.y + l.summaryBox.h - 10.0f,
                 SDL_Color{kDividerColor.r, kDividerColor.g, kDividerColor.b, 140}, 1.0f);

    ui.drawText("SCORE ACHIEVED", l.summaryBox.x + halfW * 1.5f, topY, lblSz, kSubtitleColor, 1);
    drawFittedText(ui, std::to_string(data.pendingScore) + " Points",
                   l.summaryBox.x + halfW * 1.5f, valY, halfW - 18.0f,
                   valSz, 11, kGoldColor, 1);

    const int promptSz = l.compact ? 11 : 13;
    ui.drawText("Please enter your name or nickname:",
                l.inputBox.x, l.inputBox.y - ui.lineHeight(promptSz) - 6.0f,
                promptSz, kBodyColor);

    drawSubPanel(ui, l.inputBox, SDL_Color{8, 14, 24, 245},
                 SDL_Color{104, 184, 255, 245});
    const int inputSz = l.compact ? 14 : 16;
    const float textX = l.inputBox.x + 12.0f;
    const float textY = l.inputBox.y + (l.inputBox.h - ui.lineHeight(inputSz)) * 0.5f;
    const float maxInputW = l.inputBox.w - 24.0f;

    std::string display = nameInput;
    while (!display.empty() && ui.textWidth(display, inputSz) > maxInputW - 6.0f) {
        eraseFirstUtf8Char(display);
    }

    if (display.empty()) {
        ui.drawText("Please enter your name...", textX, textY, inputSz, kMutedColor);
    } else {
        ui.drawText(display, textX, textY, inputSz, kTitleColor);
    }

    const bool caretOn = std::fmod(std::max(0.0f, data.animTime), 1.0f) < 0.55f;
    if (caretOn) {
        if (SDL_Renderer* ren = ui.renderer()) {
            const float caretX = textX + ui.textWidth(display, inputSz) + 2.0f;
            const float caretH = std::min(l.inputBox.h - 12.0f, ui.lineHeight(inputSz) + 2.0f);
            const SDL_FRect caret{caretX, l.inputBox.y + (l.inputBox.h - caretH) * 0.5f,
                                  2.0f, caretH};
            SDL_SetRenderDrawColor(ren, 120, 206, 255, 255);
            SDL_RenderFillRect(ren, &caret);
        }
    }

    const int btnSz = l.compact ? 12 : 13;
    ui.drawModernButton(l.skipBtn, "Skip", btnSz, pointInRect(mx, my, l.skipBtn));
    ui.drawModernButton(l.saveBtn, "Save Score", btnSz,
                        pointInRect(mx, my, l.saveBtn), true);
}

void drawGameOverScreen(UiDraw& ui, const Assets& assets, int viewW, int viewH,
                        float mx, float my, const DialogViewData& data) {
    const GameOverLayout l = makeGameOverLayout(viewW, viewH);
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h);

    if (SDL_Texture* art = assets.gameOverArt()) {
        int aw = 320;
        int ah = 119;
        float fw = 0.0f, fh = 0.0f;
        if (SDL_GetTextureSize(art, &fw, &fh) && fw > 0.0f && fh > 0.0f) {
            aw = int(std::lround(fw));
            ah = int(std::lround(fh));
        }
        const float pad = 4.0f;
        float scale = std::min((l.artBox.w - pad * 2.0f) / float(aw),
                               (l.artBox.h - pad * 2.0f) / float(ah));
        scale = std::min(scale, 1.6f);
        const float boxW = std::min(l.artBox.w, float(aw) * scale + pad * 2.0f);
        const float boxH = std::min(l.artBox.h, float(ah) * scale + pad * 2.0f);
        const SDL_FRect frame{
            l.artBox.x + (l.artBox.w - boxW) * 0.5f,
            l.artBox.y + (l.artBox.h - boxH) * 0.5f,
            boxW, boxH
        };
        drawFramedTexture(ui, art, aw, ah, frame, 1.6f);
    } else {
        drawSubPanel(ui, l.artBox, SDL_Color{16, 28, 48, 240}, kSubPanelBorder);
        const int sz = l.compact ? 24 : 30;
        ui.drawTextShadow("GAME OVER!",
                          l.artBox.x + l.artBox.w * 0.5f,
                          l.artBox.y + (l.artBox.h - ui.lineHeight(sz)) * 0.5f,
                          sz, kGoldColor, 1);
    }

    const int modeHandle = data.game ? data.game->level().handle : data.selectedLevel;
    const std::string modeStr = resolveModeName(data, modeHandle);
    drawFittedBadge(ui, l.modeBadge, modeStr + " Mode", l.compact ? 11 : 12, 8,
                    SDL_Color{24, 44, 76, 235},
                    SDL_Color{82, 138, 208, 220}, kAccentColor);

    const int score = data.game ? data.game->score() : 0;
    const int moves = data.game ? data.game->moves() : 0;
    const int rows = data.game ? data.game->totalRows() : 0;
    int best = score;
    if (data.highscores) {
        auto it = data.highscores->find(modeHandle);
        if (it != data.highscores->end() && !it->second.empty()) {
            best = std::max(best, it->second.front().score);
        }
    }

    struct StatTile {
        const char* label;
        std::string value;
        SDL_Color color;
    };
    const StatTile tiles[4] = {
        {"Score", std::to_string(score), kGoldColor},
        {"Mode Best", std::to_string(best), kAccentColor},
        {"Moves", std::to_string(moves), kTitleColor},
        {"Rows Cleared", std::to_string(rows), kTitleColor},
    };
    const int lblSz = l.compact ? 10 : 12;
    const int valSz = l.compact ? 18 : 22;
    for (int i = 0; i < 4; ++i) {
        const SDL_FRect& r = l.statCards[i];
        drawSubPanel(ui, r);
        const float lblH = ui.lineHeight(lblSz);
        const float valH = ui.lineHeight(valSz);
        const float topY = r.y + std::max(4.0f, (r.h - (lblH + 3.0f + valH)) * 0.5f);
        ui.drawText(tiles[i].label, r.x + r.w * 0.5f, topY, lblSz, kSubtitleColor, 1);
        drawFittedText(ui, tiles[i].value, r.x + r.w * 0.5f, topY + lblH + 3.0f,
                       r.w - 14.0f, valSz, 12, tiles[i].color, 1);
    }

    static const char* kBtnLabels[4] = {"New Game", "Highscores", "Statistics", "Close"};
    const int btnSz = l.compact ? 11 : 12;
    for (int i = 0; i < 4; ++i) {
        ui.drawModernButton(l.buttons[i], kBtnLabels[i], btnSz,
                            pointInRect(mx, my, l.buttons[i]), i == 0);
    }
}

void drawCustomModeScreen(UiDraw& ui, int viewW, int viewH,
                          float mx, float my, const DialogViewData& data,
                          const CustomLevelConfig& cfg) {
    const CustomModeLayout l = makeCustomModeLayout(viewW, viewH);
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h);

    drawHeaderBand(ui, l.panel, l.headerH, "Adjust Custom Game Mode",
                   l.compact ? 16 : 20,
                   l.compact ? "" : "Load a preset or customize rules, jokers, and weights (Shift for x5 step).",
                   11, 0.0f, l.pad);

    if (!l.compact) {
        const int pLblSz = 12;
        ui.drawText("Presets:", l.presetLabel.x,
                    l.presetLabel.y + (l.presetLabel.h - ui.lineHeight(pLblSz)) * 0.5f,
                    pLblSz, kSubtitleColor);
    }
    const int pillSz = l.compact ? 9 : 11;
    for (int i = 0; i < 8; ++i) {
        const CustomPresetSpec& ps = kCustomPresets[size_t(i)];
        const CustomLevelConfig presetCfg = CustomLevelConfig::fromLevelData(
            resolvePresetLevel(data, ps.handle));
        const bool active = cfg.equals(presetCfg);
        int fitSz = pillSz;
        while (fitSz > 8 && ui.textWidth(ps.label, fitSz) > l.presetPills[i].w - 8.0f) --fitSz;
        ui.drawModernTab(l.presetPills[i], ps.label, fitSz, active,
                         pointInRect(mx, my, l.presetPills[i]));
    }

    if (l.narrow && ui.renderer()) {
        const SDL_Rect clip{
            int(std::floor(l.bodyRect.x)),
            int(std::floor(l.bodyRect.y)),
            std::max(1, int(std::ceil(l.bodyRect.w))),
            std::max(1, int(std::ceil(l.bodyRect.h)))
        };
        SDL_SetRenderClipRect(ui.renderer(), &clip);
    }

    drawSubPanel(ui, l.leftCol);
    drawSubPanel(ui, l.rightCol);

    const float colPad = l.narrow ? 10.0f : (l.compact ? 8.0f : 12.0f);
    const int secSz = l.narrow ? 14 : (l.compact ? 12 : 14);
    ui.drawText("Board Rules", l.leftCol.x + colPad,
                l.leftCol.y + (l.compact && !l.narrow ? 5.0f : 8.0f), secSz, kAccentColor);
    ui.drawText("Jokers & Weights (0-10)", l.rightCol.x + colPad,
                l.rightCol.y + (l.compact && !l.narrow ? 5.0f : 8.0f), secSz, kAccentColor);

    {
        const float divY = l.leftCol.y + (l.narrow ? 32.0f : (l.compact ? 23.0f : 31.0f));
        const SDL_Color divCol{kDividerColor.r, kDividerColor.g, kDividerColor.b, 120};
        ui.drawHLine(l.leftCol.x + colPad, l.leftCol.x + l.leftCol.w - colPad, divY, divCol, 1.0f);
        const float divY2 = l.rightCol.y + (l.narrow ? 32.0f : (l.compact ? 23.0f : 31.0f));
        ui.drawHLine(l.rightCol.x + colPad, l.rightCol.x + l.rightCol.w - colPad, divY2, divCol, 1.0f);
    }

    const int lblSz = l.narrow ? 13 : (l.compact ? 11 : 13);
    const int valSz = l.narrow ? 13 : (l.compact ? 11 : 13);
    const int stepSz = l.narrow ? 15 : (l.compact ? 12 : 14);

    for (int r = 0; r < 7; ++r) {
        const StepperSpec& spec = kRuleSteppers[size_t(r)];
        const int val = cfg.*(spec.field);
        const SDL_FRect& rr = l.ruleRow[r];

        if (SDL_Renderer* ren = ui.renderer()) {
            SDL_SetRenderDrawColor(ren, r % 2 == 0 ? 20 : 15, r % 2 == 0 ? 32 : 24,
                                   r % 2 == 0 ? 52 : 40, 165);
            SDL_RenderFillRect(ren, &rr);
        }

        const float maxLblW = std::max(40.0f, l.ruleMinus[r].x - rr.x - 10.0f);
        const float ty = rr.y + (rr.h - ui.lineHeight(lblSz)) * 0.5f;
        drawFittedText(ui, spec.label, rr.x + 6.0f, ty, maxLblW,
                       lblSz, 8, kBodyColor, 0);

        ui.drawModernButton(l.ruleMinus[r], "-", stepSz,
                            pointInRect(mx, my, l.ruleMinus[r]),
                            false, false, val <= spec.minVal);

        drawSubPanel(ui, l.ruleBox[r], SDL_Color{8, 14, 24, 240},
                     SDL_Color{72, 108, 152, 220});
        const float vty = l.ruleBox[r].y +
                          (l.ruleBox[r].h - ui.lineHeight(valSz)) * 0.5f;
        const bool isTimedOff = (spec.field == &CustomLevelConfig::startTimeLeft && val == 0);
        const std::string valStr = isTimedOff ? "Off" : std::to_string(val);
        drawFittedText(ui, valStr,
                       l.ruleBox[r].x + l.ruleBox[r].w * 0.5f, vty,
                       l.ruleBox[r].w - 6.0f, valSz, 8,
                       isTimedOff ? kMutedColor : kTitleColor, 1);

        ui.drawModernButton(l.rulePlus[r], "+", stepSz,
                            pointInRect(mx, my, l.rulePlus[r]),
                            false, false, val >= spec.maxVal);
    }

    for (int r = 0; r < 8; ++r) {
        const WeightStepperSpec& spec = kWeightSteppers[size_t(r)];
        const int val = cfg.*(spec.field);
        const bool enabled = cfg.*(spec.enableField);
        const SDL_FRect& rr = l.weightRow[r];

        if (SDL_Renderer* ren = ui.renderer()) {
            SDL_SetRenderDrawColor(ren, r % 2 == 0 ? 20 : 15, r % 2 == 0 ? 32 : 24,
                                   r % 2 == 0 ? 52 : 40, 165);
            SDL_RenderFillRect(ren, &rr);
        }

        const float availCbTextW = std::max(24.0f, l.checkBtn[r].w - 26.0f);
        int cbSz = lblSz;
        while (cbSz > 8 && ui.textWidth(spec.label, cbSz) > availCbTextW) --cbSz;
        ui.drawModernCheckbox(l.checkBtn[r], spec.label, cbSz, enabled,
                              pointInRect(mx, my, l.checkBtn[r]));

        ui.drawModernButton(l.weightMinus[r], "-", stepSz,
                            pointInRect(mx, my, l.weightMinus[r]),
                            false, false, val <= spec.minVal);

        drawSubPanel(ui, l.weightBox[r], SDL_Color{8, 14, 24, 240},
                     enabled ? SDL_Color{72, 108, 152, 220} : SDL_Color{48, 66, 92, 180});
        const float vty = l.weightBox[r].y +
                          (l.weightBox[r].h - ui.lineHeight(valSz)) * 0.5f;
        drawFittedText(ui, std::to_string(val),
                       l.weightBox[r].x + l.weightBox[r].w * 0.5f, vty,
                       l.weightBox[r].w - 6.0f, valSz, 8,
                       (!enabled || val == 0) ? kMutedColor : kTitleColor, 1);

        ui.drawModernButton(l.weightPlus[r], "+", stepSz,
                            pointInRect(mx, my, l.weightPlus[r]),
                            false, false, val >= spec.maxVal);
    }

    if (l.narrow && ui.renderer()) {
        SDL_SetRenderClipRect(ui.renderer(), nullptr);
    }

    const int btnSz = l.compact ? 11 : 13;
    ui.drawModernButton(l.resetBtn, "Reset Defaults", btnSz,
                        pointInRect(mx, my, l.resetBtn));
    ui.drawModernButton(l.cancelBtn, "Cancel", btnSz,
                        pointInRect(mx, my, l.cancelBtn));
    ui.drawModernButton(l.applyBtn, "Apply & Play", btnSz,
                        pointInRect(mx, my, l.applyBtn), true);
}

void drawTutorialScreen(UiDraw& ui, const Assets& assets, int viewW, int viewH,
                        float mx, float my, const DialogViewData& data, int page) {
    const TutorialLayout l = makeTutorialLayout(viewW, viewH);
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h);

    const float rightReserved = (l.panel.x + l.panel.w - l.pageBadge.x) + 12.0f;
    drawHeaderBand(ui, l.panel, l.headerH, "How to Play Arcade Lines",
                   l.compact ? 16 : 20, {}, 11, rightReserved, l.pad);

    const int p = std::clamp(page, 0, 4);
    ui.drawModernBadge(l.pageBadge, "Page " + std::to_string(p + 1) + " / 5",
                       l.compact ? 11 : 12,
                       SDL_Color{28, 62, 110, 235},
                       SDL_Color{102, 174, 245, 235}, kTitleColor);

    const Texture& img = assets.tutorialPage(p);
    if (img.tex && img.w > 0 && img.h > 0) {
        drawFramedTexture(ui, img.tex, img.w, img.h, l.artBox, 1.5f);
    } else {
        drawSubPanel(ui, l.artBox);
        ui.drawText("Tutorial Illustration " + std::to_string(p + 1),
                    l.artBox.x + l.artBox.w * 0.5f,
                    l.artBox.y + l.artBox.h * 0.5f - 8.0f,
                    l.compact ? 12 : 14, kMutedColor, 1);
    }

    static const char* kPageTitles[5] = {
        "Welcome to Arcade Lines!",
        "How to Move Balls",
        "Open & Blocked Paths",
        "Special Pieces & Combos",
        "Hints & Tactics"
    };
    static const char* kPageBodies[5] = {
        "This short guide explains how to play Arcade Lines in five easy steps.\n\n"
        "The game is played on a 9x9 grid that fills with colored balls.\n\n"
        "Line up five or more balls of the same color across, down, or diagonally. "
        "Completed lines vanish and earn points!",

        "Moving a ball is easy:\n\n"
        "1. Click the ball you want to move and hold the mouse button down.\n\n"
        "2. Drag it to an empty square.\n\n"
        "3. Release the button to roll it there (or click once to pick up a ball, "
        "then click the destination square).",

        "A ball can roll to any empty square as long as there is an open lane of "
        "empty squares to reach it. It can even turn corners in a single move, like "
        "in the right picture.\n\n"
        "Balls only roll up, down, left, or right, never diagonally! The move on "
        "the left is invalid because no open path exists.",

        "Special pieces like the Paint Bucket and Dynamite help you clear balls "
        "faster and raise your score. Use them wisely!\n\n"
        "Clear lines on back-to-back moves to build a Combo bonus: the 2nd clear "
        "in a row scores 2x, the 3rd scores 3x, and so on. A move that clears "
        "nothing resets your combo.",

        "Whenever a new special piece spawns, a question-mark cloud appears above "
        "the board. Click it to see what that piece does.\n\n"
        "You now know the basics! Check 'Help' > 'Strategy Hints' anytime for easy "
        "tips on keeping the board open and getting bigger scores.\n\n"
        "Have fun playing Arcade Lines!"
    };

    drawSubPanel(ui, l.textBox);
    const float tPad = l.compact ? 10.0f : 16.0f;
    const int secSz = l.compact ? 13 : 16;
    drawFittedText(ui, kPageTitles[p], l.textBox.x + tPad, l.textBox.y + tPad,
                   l.textBox.w - tPad * 2.0f, secSz, 10, kGoldColor);
    const float bodyTop = l.textBox.y + tPad + ui.lineHeight(secSz) + (l.compact ? 8.0f : 12.0f);
    const float bodyMaxH = std::max(40.0f, l.textBox.y + l.textBox.h - tPad - bodyTop);
    drawWrappedFittedText(ui, kPageBodies[p], l.textBox.x + tPad, bodyTop,
                          l.textBox.w - tPad * 2.0f, bodyMaxH,
                          l.compact ? 12 : 14, 8, kBodyColor, 1.32f);

    const bool activeGame = data.game && data.game->moves() > 0 && !data.game->gameOver();
    const int btnSz = l.compact ? 11 : 13;
    ui.drawModernButton(l.closeBtn, "Close", btnSz, pointInRect(mx, my, l.closeBtn));
    ui.drawModernButton(l.backBtn, "Go Back", btnSz,
                        pointInRect(mx, my, l.backBtn), false, false, p == 0);
    ui.drawModernButton(l.nextBtn, "Next", btnSz,
                        pointInRect(mx, my, l.nextBtn), false, false, p == 4);
    ui.drawModernButton(l.startBtn, activeGame ? "Resume Game" : "Start the Game!",
                        btnSz, pointInRect(mx, my, l.startBtn), true);
}

void drawHintScreen(UiDraw& ui, const Assets& assets, int viewW, int viewH,
                    float mx, float my, const DialogViewData& data,
                    bool dontShowAgain) {
    const Texture* img = data.hintImageKey.empty()
        ? nullptr
        : assets.hintImage(data.hintImageKey);
    const bool hasHintTex = (img && img->tex && img->w > 0 && img->h > 0);
    const Sprite fallbackSpr = (!hasHintTex && !data.hintImageKey.empty())
        ? assets.hintSprite(data.hintImageKey)
        : Sprite{};
    SDL_Texture* sprTex = fallbackSpr.valid ? assets.textureFor(fallbackSpr) : nullptr;
    const bool hasSpriteFallback = (sprTex && fallbackSpr.src.w > 0.0f && fallbackSpr.src.h > 0.0f);
    const bool hasImg = hasHintTex || hasSpriteFallback;
    const HintLayout l = makeHintLayout(viewW, viewH, hasImg);

    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h);
    const float bt = ui.borderThickness(1.0f);
    ui.drawGradientRect(l.panel.x + bt * 2.0f, l.panel.y + bt * 2.0f,
                        std::max(1.0f, l.panel.w - bt * 4.0f), l.headerH,
                        SDL_Color{30, 52, 86, 185}, SDL_Color{16, 26, 44, 40});
    ui.drawHLine(l.panel.x + l.pad, l.panel.x + l.panel.w - l.pad, l.panel.y + l.headerH,
                 kDividerColor, 1.0f);

    ui.drawModernBadge(l.badge, "HINT", l.compact ? 10 : 11,
                       SDL_Color{36, 86, 152, 235},
                       SDL_Color{110, 192, 255, 235}, kTitleColor);

    const std::string title = data.hintTitle.empty() ? "Game Tip" : data.hintTitle;
    const float titleX = l.badge.x + l.badge.w + 10.0f;
    const float titleMaxW = std::max(60.0f, l.panel.x + l.panel.w - l.pad - titleX);
    const int titleSz = l.compact ? 15 : 18;
    const float titleY = l.panel.y + (l.headerH - ui.lineHeight(titleSz)) * 0.5f;
    drawFittedText(ui, title, titleX, titleY, titleMaxW, titleSz, 10, kTitleColor);

    if (hasHintTex) {
        drawFramedTexture(ui, img->tex, img->w, img->h, l.artBox, 2.0f);
    } else if (hasSpriteFallback && ui.renderer()) {
        drawSubPanel(ui, l.artBox, SDL_Color{8, 13, 24, 240}, kSubPanelBorder);
        const float pad = 10.0f;
        const float availW = std::max(1.0f, l.artBox.w - pad * 2.0f);
        const float availH = std::max(1.0f, l.artBox.h - pad * 2.0f);
        const float scale = std::min(2.0f, std::min(availW / fallbackSpr.src.w, availH / fallbackSpr.src.h));
        const float dw = fallbackSpr.src.w * scale;
        const float dh = fallbackSpr.src.h * scale;
        const SDL_FRect dst{
            l.artBox.x + (l.artBox.w - dw) * 0.5f,
            l.artBox.y + (l.artBox.h - dh) * 0.5f,
            dw, dh
        };
        SDL_RenderTexture(ui.renderer(), sprTex, &fallbackSpr.src, &dst);
    }

    drawSubPanel(ui, l.textBox);
    const float tPad = l.compact ? 10.0f : 14.0f;
    drawWrappedFittedText(ui, data.hintBody,
                          l.textBox.x + tPad, l.textBox.y + tPad,
                          l.textBox.w - tPad * 2.0f,
                          l.textBox.h - tPad * 2.0f,
                          l.compact ? 12 : 14, 9, kBodyColor, 1.34f);

    ui.drawModernCheckbox(l.checkbox, "Don't show this window again",
                          l.compact ? 11 : 12, dontShowAgain,
                          pointInRect(mx, my, l.checkbox));
    ui.drawModernButton(l.okBtn, "OK", l.compact ? 12 : 13,
                        pointInRect(mx, my, l.okBtn), true);
}

void drawConfirmScreen(UiDraw& ui, int viewW, int viewH,
                       float mx, float my, ConfirmKind kind,
                       const std::string& title, const std::string& message) {
    const ConfirmLayout l = makeConfirmLayout(viewW, viewH, kind);
    const bool isDanger = (kind == ConfirmKind::ResetHighscores ||
                           kind == ConfirmKind::ResetStats);
    const SDL_Color border = isDanger
        ? SDL_Color{206, 94, 98, 240}
        : SDL_Color{76, 122, 182, 235};
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h, border);

    const std::string shownTitle = title.empty()
        ? (isDanger ? "Warning!" : "Please Confirm")
        : title;
    drawHeaderBand(ui, l.panel, l.headerH, shownTitle,
                   l.compact ? 15 : 18, {}, 11, 0.0f, l.pad);

    drawSubPanel(ui, l.bodyBox);
    const float tPad = l.compact ? 10.0f : 14.0f;
    drawWrappedFittedText(ui, message, l.bodyBox.x + tPad, l.bodyBox.y + tPad,
                          l.bodyBox.w - tPad * 2.0f,
                          l.bodyBox.h - tPad * 2.0f,
                          l.compact ? 12 : 14, 9, kBodyColor, 1.34f);

    const int btnSz = l.compact ? 11 : 13;
    if (l.singleButton) {
        ui.drawModernButton(l.okBtn, "OK", btnSz,
                            pointInRect(mx, my, l.okBtn), true);
    } else {
        ui.drawModernButton(l.cancelBtn, "Cancel", btnSz,
                            pointInRect(mx, my, l.cancelBtn));
        ui.drawModernButton(l.okBtn, "Yes, Confirm", btnSz,
                            pointInRect(mx, my, l.okBtn), !isDanger, isDanger);
    }
}

void drawPersonalLetterScreen(UiDraw& ui, const Assets& assets, int viewW, int viewH,
                              float mx, float my) {
    const SimpleCloseLayout l = makeSimpleCloseLayout(740.0f, 500.0f, viewW, viewH);
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h,
                     SDL_Color{218, 178, 86, 240});

    const float badgeW = l.compact ? 148.0f : 190.0f;
    const float badgeH = l.compact ? 22.0f : 26.0f;
    const SDL_FRect badge{l.panel.x + l.panel.w - l.pad - badgeW,
                          l.panel.y + (l.headerH - badgeH) * 0.5f,
                          badgeW, badgeH};
    drawHeaderBand(ui, l.panel, l.headerH, "Great Job! Congratulations",
                   l.compact ? 15 : 19, {}, 11, badgeW + 12.0f, l.pad);
    drawFittedBadge(ui, badge, "600+ POINTS MASTER", l.compact ? 10 : 11, 8,
                    SDL_Color{76, 56, 18, 235},
                    SDL_Color{228, 186, 86, 240}, kGoldColor);

    const float gap = l.compact ? 10.0f : 16.0f;
    SDL_FRect leftArt{};
    SDL_FRect letterBox{};
    if (l.narrow) {
        const float artH = std::min(130.0f, l.body.h * 0.34f);
        leftArt = SDL_FRect{l.body.x, l.body.y, l.body.w, artH};
        letterBox = SDL_FRect{l.body.x, l.body.y + artH + gap,
                              l.body.w, std::max(80.0f, l.body.h - artH - gap)};
    } else {
        const float leftW = l.compact ? 136.0f : 176.0f;
        leftArt = SDL_FRect{l.body.x, l.body.y, leftW, l.body.h};
        letterBox = SDL_FRect{leftArt.x + leftW + gap, l.body.y,
                              l.body.w - leftW - gap, l.body.h};
    }
    drawSubPanel(ui, leftArt, kSubPanelFill, SDL_Color{186, 150, 74, 210});
    const Texture& art0 = assets.personalArt(0);
    if (art0.tex && art0.w > 0 && art0.h > 0 && ui.renderer()) {
        const SDL_FRect bgDst{leftArt.x + 2.0f, leftArt.y + 2.0f,
                              std::max(1.0f, leftArt.w - 4.0f),
                              std::max(1.0f, leftArt.h - 4.0f)};
        SDL_RenderTexture(ui.renderer(), art0.tex, nullptr, &bgDst);
    }

    const float artPad = l.compact ? 8.0f : 12.0f;
    SDL_FRect slot1{};
    SDL_FRect slot2{};
    if (l.narrow) {
        const float slotW = std::max(40.0f, (leftArt.w - artPad * 3.0f) * 0.5f);
        slot1 = SDL_FRect{leftArt.x + artPad, leftArt.y + artPad,
                          slotW, std::max(30.0f, leftArt.h - artPad * 2.0f)};
        slot2 = SDL_FRect{slot1.x + slotW + artPad, leftArt.y + artPad,
                          slotW, slot1.h};
    } else {
        const float slotH = std::max(40.0f, (leftArt.h - artPad * 3.0f) * 0.5f);
        slot1 = SDL_FRect{leftArt.x + artPad, leftArt.y + artPad,
                          leftArt.w - artPad * 2.0f, slotH};
        slot2 = SDL_FRect{leftArt.x + artPad, slot1.y + slotH + artPad,
                          leftArt.w - artPad * 2.0f, slotH};
    }

    auto drawCompositeArt = [&](const Texture& tex, const SDL_FRect& slot,
                                const char* fallback) {
        if (tex.tex && tex.w > 0 && tex.h > 0 && ui.renderer()) {
            const float scale = std::min(slot.w / float(tex.w), slot.h / float(tex.h));
            const float dw = float(tex.w) * scale;
            const float dh = float(tex.h) * scale;
            const SDL_FRect dst{slot.x + (slot.w - dw) * 0.5f,
                                slot.y + (slot.h - dh) * 0.5f, dw, dh};
            SDL_RenderTexture(ui.renderer(), tex.tex, nullptr, &dst);
        } else {
            drawSubPanel(ui, slot, SDL_Color{14, 24, 42, 220}, SDL_Color{186, 150, 74, 180});
            ui.drawText(fallback, slot.x + slot.w * 0.5f,
                        slot.y + slot.h * 0.5f - 6.0f, 11, kMutedColor, 1);
        }
    };
    drawCompositeArt(assets.personalArt(1), slot1, "Bonus Themes");
    drawCompositeArt(assets.personalArt(2), slot2, "Special Pieces");

    drawSubPanel(ui, letterBox, SDL_Color{15, 24, 40, 232},
                 SDL_Color{140, 120, 72, 180});

    static const char* kLetterCopy =
        "You have reached a highscore of more than 600 points. You are a true master of the game!\n\n"
        "In the original 1.81 release of Arcade Lines, reaching 600 points unlocked a special surprise "
        "tribute from author Adrian Grigore (Lobstersoft), featuring two Ancient Egyptian desktop themes "
        "and a companion screensaver.\n\n"
        "This open-source C++/SDL3 reconstruction preserves the original milestone artwork as a "
        "tribute to Arcade Lines 1.81 and your achievement.";

    const float tPad = l.compact ? 12.0f : 18.0f;
    drawWrappedFittedText(ui, kLetterCopy,
                          letterBox.x + tPad, letterBox.y + tPad,
                          letterBox.w - tPad * 2.0f,
                          letterBox.h - tPad * 2.0f,
                          l.compact ? 13 : 15, 9, kBodyColor, 1.38f);

    ui.drawModernButton(l.closeBtn, "Close", l.compact ? 11 : 13,
                        pointInRect(mx, my, l.closeBtn), true);
}

void drawStrategyHintsScreen(UiDraw& ui, int viewW, int viewH,
                             float mx, float my) {
    const SimpleCloseLayout l = makeSimpleCloseLayout(780.0f, 540.0f, viewW, viewH);
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h);

    drawHeaderBand(ui, l.panel, l.headerH, "Strategy Hints",
                   l.compact ? 16 : 20,
                   l.compact ? "" : "Easy tips for keeping paths open, scoring big lines, combos, and special pieces.",
                   11, 0.0f, l.pad);

    struct TacticCard {
        const char* title;
        const char* body;
        SDL_Color accent;
    };
    static const TacticCard kCards[6] = {
        {"Keep Paths Open",
         "Leave open lanes through the middle so balls can cross the board. Try not to "
         "wall off corners or trap balls in small pockets unless you are clearing a line.",
         {98, 184, 255, 255}},
        {"Score More on Diagonals",
         "Diagonal lines count as one ball longer (a 5-ball diagonal scores 5 pts instead "
         "of 3). Favor diagonals when building big lines.",
         {92, 214, 148, 255}},
        {"Plan Back-to-Back Combos",
         "Clearing lines on consecutive moves multiplies your points (2x, 3x, 4x...). "
         "Leave 4-ball setups ready on the board so you can clear one right after another.",
         {255, 214, 108, 255}},
        {"Fans & Dynamite",
         "Fans cannot be moved and blow the nearest straight-line ball away, so clear "
         "them early. Save Dynamite for a crowded board to blast away an entire color.",
         {248, 134, 86, 255}},
        {"Paint Buckets & Multipliers",
         "Paint Buckets recolor nearby balls in a 5x5 square and often start chain clears. "
         "Pair 3x, 6x, and 9x Multipliers with diagonals or 6+ ball lines for huge points.",
         {196, 138, 248, 255}},
        {"Saving Time",
         "In Time Based mode, clearing 6+ balls adds +4 to +25 seconds, and combos grant "
         "bonus time too. Clear Hourglasses quickly for +15 seconds each.",
         {96, 218, 232, 255}},
    };

    const float gap = l.compact ? 8.0f : 12.0f;
    if (l.narrow) {
        const float cardH = 114.0f;
        const float totalH = 6.0f * cardH + 5.0f * gap;
        const float maxScroll = std::max(0.0f, totalH - l.body.h);
        const float scroll = std::clamp(g_scrollY, 0.0f, maxScroll);
        if (SDL_Renderer* ren = ui.renderer()) {
            const SDL_Rect clip{int(std::floor(l.body.x)), int(std::floor(l.body.y)),
                                std::max(1, int(std::ceil(l.body.w))),
                                std::max(1, int(std::ceil(l.body.h)))};
            SDL_SetRenderClipRect(ren, &clip);
        }
        const float cPad = 10.0f;
        const int headSz = 13;
        for (int i = 0; i < 6; ++i) {
            const SDL_FRect card{
                l.body.x,
                l.body.y - scroll + float(i) * (cardH + gap),
                l.body.w,
                cardH
            };
            drawSubPanel(ui, card);
            if (SDL_Renderer* ren = ui.renderer()) {
                SDL_FRect bar{card.x + 1.0f, card.y + 6.0f, 3.0f, std::max(8.0f, card.h - 12.0f)};
                SDL_SetRenderDrawColor(ren, kCards[i].accent.r, kCards[i].accent.g,
                                       kCards[i].accent.b, 235);
                SDL_RenderFillRect(ren, &bar);
            }
            drawFittedText(ui, kCards[i].title, card.x + cPad + 4.0f, card.y + 8.0f,
                           card.w - cPad * 2.0f - 4.0f, headSz, 10, kCards[i].accent);
            const float textTop = card.y + 8.0f + ui.lineHeight(headSz) + 4.0f;
            const float textMaxH = std::max(24.0f, card.y + card.h - 8.0f - textTop);
            drawWrappedFittedText(ui, kCards[i].body, card.x + cPad + 4.0f, textTop,
                                  card.w - cPad * 2.0f - 4.0f, textMaxH,
                                  12, 9, kBodyColor, 1.26f);
        }
        if (SDL_Renderer* ren = ui.renderer()) {
            SDL_SetRenderClipRect(ren, nullptr);
        }
    } else {
        const float cardW = (l.body.w - gap) * 0.5f;
        const float cardH = (l.body.h - gap * 2.0f) / 3.0f;
        const float cPad = l.compact ? 8.0f : 12.0f;
        const int headSz = l.compact ? 11 : 13;

        for (int i = 0; i < 6; ++i) {
            const int row = i / 2;
            const int col = i % 2;
            const SDL_FRect card{
                l.body.x + float(col) * (cardW + gap),
                l.body.y + float(row) * (cardH + gap),
                cardW,
                cardH
            };
            drawSubPanel(ui, card);
            if (SDL_Renderer* ren = ui.renderer()) {
                SDL_FRect bar{card.x + 1.0f, card.y + 6.0f, 3.0f, std::max(8.0f, card.h - 12.0f)};
                SDL_SetRenderDrawColor(ren, kCards[i].accent.r, kCards[i].accent.g,
                                       kCards[i].accent.b, 235);
                SDL_RenderFillRect(ren, &bar);
            }
            drawFittedText(ui, kCards[i].title, card.x + cPad + 4.0f, card.y + (l.compact ? 6.0f : 8.0f),
                           card.w - cPad * 2.0f - 4.0f, headSz, 9, kCards[i].accent);
            const float textTop = card.y + (l.compact ? 6.0f : 8.0f) + ui.lineHeight(headSz) + 4.0f;
            const float textMaxH = std::max(24.0f, card.y + card.h - 6.0f - textTop);
            drawWrappedFittedText(ui, kCards[i].body, card.x + cPad + 4.0f, textTop,
                                  card.w - cPad * 2.0f - 4.0f, textMaxH,
                                  l.compact ? 11 : 12, 8, kBodyColor, 1.24f);
        }
    }

    ui.drawModernButton(l.closeBtn, "Close", l.compact ? 11 : 13,
                        pointInRect(mx, my, l.closeBtn), true);
}

void drawDetailedRulesScreen(UiDraw& ui, int viewW, int viewH,
                             float mx, float my) {
    const SimpleCloseLayout l = makeSimpleCloseLayout(780.0f, 550.0f, viewW, viewH);
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h);

    drawHeaderBand(ui, l.panel, l.headerH, "Detailed Game Rules",
                   l.compact ? 16 : 20,
                   l.compact ? "" : "Movement, line matching, scoring table, and special piece behaviors.",
                   11, 0.0f, l.pad);

    const float gap = l.compact ? 10.0f : 14.0f;
    SDL_FRect leftCard{};
    SDL_FRect rightCard{};
    if (l.narrow) {
        const float leftH = 380.0f;
        const float rightH = 440.0f;
        const float totalH = leftH + gap + rightH;
        const float maxScroll = std::max(0.0f, totalH - l.body.h);
        const float scroll = std::clamp(g_scrollY, 0.0f, maxScroll);
        if (SDL_Renderer* ren = ui.renderer()) {
            const SDL_Rect clip{int(std::floor(l.body.x)), int(std::floor(l.body.y)),
                                std::max(1, int(std::ceil(l.body.w))),
                                std::max(1, int(std::ceil(l.body.h)))};
            SDL_SetRenderClipRect(ren, &clip);
        }
        leftCard = SDL_FRect{l.body.x, l.body.y - scroll, l.body.w, leftH};
        rightCard = SDL_FRect{l.body.x, l.body.y - scroll + leftH + gap, l.body.w, rightH};
    } else {
        const float colW = (l.body.w - gap) * 0.5f;
        leftCard = SDL_FRect{l.body.x, l.body.y, colW, l.body.h};
        rightCard = SDL_FRect{l.body.x + colW + gap, l.body.y, colW, l.body.h};
    }
    drawSubPanel(ui, leftCard);
    drawSubPanel(ui, rightCard);

    const float cPad = l.compact ? 10.0f : 14.0f;
    const int secSz = l.compact ? 12 : 14;

    // Left column: core rules + scoring table
    ui.drawText("Core Rules & Scoring", leftCard.x + cPad,
                leftCard.y + (l.compact ? 7.0f : 10.0f), secSz, kAccentColor);
    const float rulesTop = leftCard.y + (l.compact ? 26.0f : 34.0f);
    const float rulesH = l.compact ? 84.0f : 108.0f;
    static const char* kCoreSummary =
        "- Move one ball per turn through connected open squares (up, down, left, right only).\n"
        "- Line up 5 or more matching balls across, down, or diagonally to clear them.\n"
        "- Clearing turns spawn no new balls and raise your combo multiplier (2x, 3x, 4x...).";
    drawWrappedFittedText(ui, kCoreSummary, leftCard.x + cPad, rulesTop,
                          leftCard.w - cPad * 2.0f, rulesH,
                          l.compact ? 11 : 12, 8, kBodyColor, 1.24f);

    const float tblTop = rulesTop + rulesH + (l.compact ? 4.0f : 8.0f);
    const float tblH = std::max(80.0f, leftCard.y + leftCard.h - cPad - tblTop);
    const SDL_FRect scoreTable{leftCard.x + cPad, tblTop, leftCard.w - cPad * 2.0f, tblH};
    drawSubPanel(ui, scoreTable, SDL_Color{9, 15, 26, 235}, kSubPanelBorder);

    struct ScoreRow {
        const char* item;
        const char* val;
        SDL_Color color;
    };
    static const ScoreRow kScoreRows[8] = {
        {"5 Balls in a Row", "3 pts", kTitleColor},
        {"6 Balls in a Row", "5 pts", kTitleColor},
        {"7 Balls in a Row", "8 pts", kTitleColor},
        {"8 Balls in a Row", "12 pts", kTitleColor},
        {"9 Balls in a Row", "17 pts", kTitleColor},
        {"Diagonal Row", "+1 effective length", kAccentColor},
        {"Multipliers", "3x / 6x / 9x row pts", kGoldColor},
        {"Combos", "x2, x3, x4... move pts", kGoldColor},
    };
    const float sRowH = scoreTable.h / 8.0f;
    const int sSz = l.compact ? 10 : 12;
    SDL_Renderer* ren = ui.renderer();
    for (int i = 0; i < 8; ++i) {
        const SDL_FRect rr{scoreTable.x + 1.0f, scoreTable.y + float(i) * sRowH,
                           scoreTable.w - 2.0f, sRowH};
        if (ren && i % 2 == 0) {
            SDL_SetRenderDrawColor(ren, 20, 32, 52, 150);
            SDL_RenderFillRect(ren, &rr);
        }
        const float ty = rr.y + (rr.h - ui.lineHeight(sSz)) * 0.5f;
        drawFittedText(ui, kScoreRows[i].item, rr.x + 8.0f, ty,
                       rr.w * 0.50f, sSz, 8, kBodyColor, 0);
        drawFittedText(ui, kScoreRows[i].val, rr.x + rr.w - 8.0f, ty,
                       rr.w * 0.48f, sSz, 8, kScoreRows[i].color, 2);
    }

    // Right column: Special pieces
    ui.drawText("Special Game Pieces", rightCard.x + cPad,
                rightCard.y + (l.compact ? 7.0f : 10.0f), secSz, kAccentColor);

    struct SpecialDesc {
        const char* name;
        const char* desc;
        SDL_Color badge;
    };
    static const SpecialDesc kSpecials[8] = {
        {"Two-Color", "Counts as either of its two displayed colors.", {82, 168, 238, 255}},
        {"Joker", "Matches any color (needs at least 1 real color).", {218, 122, 240, 255}},
        {"Multiplier", "Wildcard; 3x, 6x, or 9x multiplies the line's points.", {248, 202, 76, 255}},
        {"Paint Bucket", "Wildcard; recolors nearby balls in a 5x5 square.", {92, 212, 148, 255}},
        {"Dynamite", "Wildcard; blasts all balls of the line's main color.", {240, 96, 92, 255}},
        {"Fan", "Cannot move; wildcard that blows one nearby ball away.", {142, 198, 246, 255}},
        {"Hourglass", "Time mode wildcard; adds +15 seconds when cleared.", {110, 224, 232, 255}},
        {"Magnet", "Wildcard; pulls the nearest ball in a straight lane next to it.", {232, 96, 96, 255}},
    };
    const float spTop = rightCard.y + (l.compact ? 26.0f : 34.0f);
    const float spH = std::max(70.0f, rightCard.y + rightCard.h - cPad - spTop);
    const float spStep = spH / 8.0f;
    const float spRowH = spStep - 3.0f;
    const int spNameSz = l.compact ? 10 : 12;
    const int spDescSz = l.compact ? 10 : 11;

    for (int i = 0; i < 8; ++i) {
        const SDL_FRect rr{rightCard.x + cPad, spTop + float(i) * spStep,
                           rightCard.w - cPad * 2.0f, spRowH};
        if (ren) {
            SDL_SetRenderDrawColor(ren, i % 2 == 0 ? 20 : 15, i % 2 == 0 ? 32 : 24,
                                   i % 2 == 0 ? 52 : 40, 165);
            SDL_RenderFillRect(ren, &rr);
        }
        const float badgeW = l.compact ? 84.0f : 98.0f;
        const float badgeH = std::min(rr.h - 4.0f, l.compact ? 20.0f : 24.0f);
        const SDL_FRect b{rr.x + 4.0f, rr.y + (rr.h - badgeH) * 0.5f, badgeW, badgeH};
        drawFittedBadge(ui, b, kSpecials[i].name, spNameSz, 8,
                        SDL_Color{22, 36, 58, 230},
                        kSpecials[i].badge, kSpecials[i].badge);

        const float descX = b.x + badgeW + 8.0f;
        const float descW = std::max(40.0f, rr.x + rr.w - descX - 4.0f);
        const float maxDescH = std::max(14.0f, rr.h - 4.0f);
        int chosenSz = 8;
        for (int sz = spDescSz; sz >= 8; --sz) {
            if (measureWrappedHeight(ui, kSpecials[i].desc, descW, sz, 1.18f) <= maxDescH + 1.0f) {
                chosenSz = sz;
                break;
            }
        }
        const float textH = measureWrappedHeight(ui, kSpecials[i].desc, descW, chosenSz, 1.18f);
        const float textY = rr.y + std::max(2.0f, (rr.h - textH) * 0.5f);
        ui.drawWrappedText(kSpecials[i].desc, descX, textY, descW,
                           chosenSz, kBodyColor, 1.18f);
    }

    if (l.narrow && ren) {
        SDL_SetRenderClipRect(ren, nullptr);
    }

    ui.drawModernButton(l.closeBtn, "Close", l.compact ? 11 : 13,
                        pointInRect(mx, my, l.closeBtn), true);
}

void drawAboutScreen(UiDraw& ui, int viewW, int viewH,
                     float mx, float my) {
    const SimpleCloseLayout l = makeSimpleCloseLayout(560.0f, 380.0f, viewW, viewH);
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h);

    drawHeaderBand(ui, l.panel, l.headerH, "About Arcade Lines",
                   l.compact ? 16 : 20, {}, 11, 0.0f, l.pad);

    const float badgeW = std::min(l.body.w, 460.0f);
    const float badgeH = l.compact ? 26.0f : 30.0f;
    const SDL_FRect badge{l.body.x + (l.body.w - badgeW) * 0.5f, l.body.y, badgeW, badgeH};
    drawFittedBadge(ui, badge, "Arcade Lines - 1.81 Open Source C++/SDL3 Reconstruction",
                    l.compact ? 11 : 12, 8,
                    SDL_Color{28, 62, 108, 235},
                    SDL_Color{104, 182, 250, 235}, kTitleColor);

    const float boxY = badge.y + badgeH + (l.compact ? 10.0f : 14.0f);
    const SDL_FRect infoBox{l.body.x, boxY, l.body.w,
                            std::max(80.0f, l.body.y + l.body.h - boxY)};
    drawSubPanel(ui, infoBox);

    static const char* kAboutCopy =
        "A clean-room C++20 / SDL3 reconstruction of Arcade Lines 1.81, faithfully preserving "
        "original board mechanics, level parameters, scoring, special pieces, and deterministic RNG.\n\n"
        "Original game by Adrian Grigore / Lobstersoft (2002–2008). This community port is an "
        "independent open-source project and is not affiliated with or endorsed by Lobstersoft.\n\n"
        "Original art, typography atlases, level definitions, and audio are loaded at runtime from "
        "your local Arcade Lines installation and are not redistributed with the port.\n\n"
        "Port source code is open source under the GNU General Public License (GPL).";

    const float tPad = l.compact ? 10.0f : 16.0f;
    drawWrappedFittedText(ui, kAboutCopy, infoBox.x + tPad, infoBox.y + tPad,
                          infoBox.w - tPad * 2.0f, infoBox.h - tPad * 2.0f,
                          l.compact ? 12 : 13, 8, kBodyColor, 1.32f);

    ui.drawModernButton(l.closeBtn, "Close", l.compact ? 11 : 13,
                        pointInRect(mx, my, l.closeBtn), true);
}

std::string buildSubmittedName(const std::string& raw) {
    const std::string trimmed = trimWhitespace(raw);
    return trimmed.empty() ? std::string("Player") : trimmed;
}

DialogAction makeAction(DialogActionType type,
                        Screen target = Screen::Game,
                        int intParam = 0,
                        bool boolParam = false,
                        std::string textParam = {}) {
    DialogAction a;
    a.type = type;
    a.targetScreen = target;
    a.intParam = intParam;
    a.boolParam = boolParam;
    a.textParam = std::move(textParam);
    return a;
}

} // namespace

// ---------- Dialogs State Helpers ----------

void Dialogs::setMetrics(const ViewMetrics& metrics) {
    metrics_ = metrics;
    g_vm = metrics;
}

void Dialogs::resetScroll() {
    scrollY_ = 0.0f;
    g_scrollY = 0.0f;
    touchDragging_ = false;
    touchMoved_ = 0.0f;
}

SDL_FRect Dialogs::nameInputRect(int viewW, int viewH) const {
    return makeNameEntryLayout(viewW, viewH).inputBox;
}

bool Dialogs::handleTouchDown(Screen screen, int viewW, int viewH, float mx, float my) {
    (void)screen;
    (void)viewW;
    (void)viewH;
    (void)mx;
    (void)my;
    touchDragging_ = true;
    touchLastY_ = my;
    touchMoved_ = 0.0f;
    return true;
}

bool Dialogs::handleTouchMotion(Screen screen, int viewW, int viewH, float mx, float my) {
    (void)mx;
    if (!touchDragging_) return false;
    const float dy = my - touchLastY_;
    touchLastY_ = my;
    touchMoved_ += std::abs(dy);
    if (touchMoved_ > 8.0f && g_vm.narrow) {
        float maxScroll = 0.0f;
        if (screen == Screen::CustomMode) {
            maxScroll = makeCustomModeLayout(viewW, viewH).scrollMax;
        } else if (screen == Screen::StrategyHints) {
            const SimpleCloseLayout l = makeSimpleCloseLayout(780.0f, 540.0f, viewW, viewH);
            maxScroll = std::max(0.0f, 6.0f * 114.0f + 5.0f * 8.0f - l.body.h);
        } else if (screen == Screen::DetailedRules) {
            const SimpleCloseLayout l = makeSimpleCloseLayout(780.0f, 550.0f, viewW, viewH);
            maxScroll = std::max(0.0f, 380.0f + 10.0f + 440.0f - l.body.h);
        }
        scrollY_ = std::clamp(scrollY_ - dy, 0.0f, maxScroll);
        g_scrollY = scrollY_;
    }
    return true;
}

bool Dialogs::handleTouchUp(Screen screen, int viewW, int viewH, float mx, float my,
                            const DialogViewData& data, DialogAction& outAction) {
    const bool wasDrag = touchMoved_ > 10.0f;
    touchDragging_ = false;
    touchMoved_ = 0.0f;
    if (wasDrag) {
        outAction = {};
        return true;
    }
    outAction = handleClick(screen, viewW, viewH, mx, my, data);
    return true;
}

void Dialogs::setStatsTab(int tab) {
    statsTab_ = std::clamp(tab, 0, 2);
}

void Dialogs::setTutorialPage(int p) {
    tutorialPage_ = std::clamp(p, 0, 4);
}

void Dialogs::beginCustomMode(const CustomLevelConfig& cfg) {
    customDraft_ = cfg;
    customDraft_.clamp();
}

void Dialogs::openConfirm(ConfirmKind kind, const std::string& title,
                          const std::string& message) {
    confirmKind_ = kind;
    confirmTitle_ = title;
    confirmMessage_ = message;
}

void Dialogs::beginNameEntry(const std::string& initialName) {
    nameInput_.clear();
    if (!initialName.empty()) {
        handleTextInput(Screen::NameEntry, initialName.c_str());
    }
}

// ---------- Rendering ----------

void Dialogs::draw(UiDraw& ui, const Assets& assets, Screen screen,
                   int viewW, int viewH, float mouseX, float mouseY,
                   const DialogViewData& data) {
    if (screen == Screen::Game) return;

    ui.drawBackdropDim(float(viewW), float(viewH), 175);

    switch (screen) {
    case Screen::Game:
        break;
    case Screen::Statistics:
        drawStatisticsScreen(ui, viewW, viewH, mouseX, mouseY, data,
                             statsTab_, statsAllTime_);
        break;
    case Screen::Highscores:
        drawHighscoresScreen(ui, viewW, viewH, mouseX, mouseY, data);
        break;
    case Screen::NameEntry:
        drawNameEntryScreen(ui, viewW, viewH, mouseX, mouseY, data, nameInput_);
        break;
    case Screen::GameOver:
        drawGameOverScreen(ui, assets, viewW, viewH, mouseX, mouseY, data);
        break;
    case Screen::CustomMode:
        drawCustomModeScreen(ui, viewW, viewH, mouseX, mouseY, data, customDraft_);
        break;
    case Screen::Tutorial:
        drawTutorialScreen(ui, assets, viewW, viewH, mouseX, mouseY, data, tutorialPage_);
        break;
    case Screen::Hint:
        drawHintScreen(ui, assets, viewW, viewH, mouseX, mouseY, data,
                       hintDontShowAgain_);
        break;
    case Screen::Confirm:
        drawConfirmScreen(ui, viewW, viewH, mouseX, mouseY, confirmKind_,
                          confirmTitle_, confirmMessage_);
        break;
    case Screen::PersonalLetter:
        drawPersonalLetterScreen(ui, assets, viewW, viewH, mouseX, mouseY);
        break;
    case Screen::StrategyHints:
        drawStrategyHintsScreen(ui, viewW, viewH, mouseX, mouseY);
        break;
    case Screen::DetailedRules:
        drawDetailedRulesScreen(ui, viewW, viewH, mouseX, mouseY);
        break;
    case Screen::About:
        drawAboutScreen(ui, viewW, viewH, mouseX, mouseY);
        break;
    }
}

// ---------- Mouse Input ----------

DialogAction Dialogs::handleClick(Screen screen, int viewW, int viewH,
                                  float mx, float my, const DialogViewData& data) {
    switch (screen) {
    case Screen::Game:
        return {};
    case Screen::Statistics: {
        const StatisticsLayout l = makeStatisticsLayout(viewW, viewH);
        if (pointInRect(mx, my, l.thisGamePill)) {
            statsAllTime_ = false;
            return {};
        }
        if (pointInRect(mx, my, l.allTimePill)) {
            statsAllTime_ = true;
            return {};
        }
        for (int i = 0; i < 3; ++i) {
            if (pointInRect(mx, my, l.tabs[i])) {
                statsTab_ = i;
                return {};
            }
        }
        if (pointInRect(mx, my, l.resetBtn)) {
            return makeAction(DialogActionType::ResetStatsRequest);
        }
        if (pointInRect(mx, my, l.closeBtn)) {
            return makeAction(DialogActionType::CloseToGame);
        }
        return {};
    }
    case Screen::Highscores: {
        const HighscoresLayout l = makeHighscoresLayout(viewW, viewH,
                                                        !data.highscoreNotice.empty());
        if (pointInRect(mx, my, l.allTimePill)) {
            if (data.highscoreThisMonth) {
                return makeAction(DialogActionType::ToggleHighscoresMonth,
                                  Screen::Highscores, 0, false);
            }
            return {};
        }
        if (pointInRect(mx, my, l.thisMonthPill)) {
            if (!data.highscoreThisMonth) {
                return makeAction(DialogActionType::ToggleHighscoresMonth,
                                  Screen::Highscores, 0, true);
            }
            return {};
        }
        for (int i = 0; i < 8; ++i) {
            if (pointInRect(mx, my, l.modePills[i])) {
                return makeAction(DialogActionType::SwitchHighscoreMode,
                                  Screen::Highscores, l.modeHandles[i]);
            }
        }
        if (pointInRect(mx, my, l.resetBtn)) {
            return makeAction(DialogActionType::ResetHighscoresRequest);
        }
        if (pointInRect(mx, my, l.okBtn)) {
            return makeAction(DialogActionType::CloseToGame);
        }
        return {};
    }
    case Screen::NameEntry: {
        const NameEntryLayout l = makeNameEntryLayout(viewW, viewH);
        if (pointInRect(mx, my, l.saveBtn)) {
            return makeAction(DialogActionType::SubmitHighscoreName,
                              Screen::Highscores, data.pendingMode, false,
                              buildSubmittedName(nameInput_));
        }
        if (pointInRect(mx, my, l.skipBtn)) {
            return makeAction(DialogActionType::SkipHighscoreName);
        }
        return {};
    }
    case Screen::GameOver: {
        const GameOverLayout l = makeGameOverLayout(viewW, viewH);
        if (pointInRect(mx, my, l.buttons[0])) {
            return makeAction(DialogActionType::NewGame);
        }
        if (pointInRect(mx, my, l.buttons[1])) {
            const int mode = data.game ? data.game->level().handle : data.selectedLevel;
            return makeAction(DialogActionType::OpenScreen, Screen::Highscores, mode);
        }
        if (pointInRect(mx, my, l.buttons[2])) {
            return makeAction(DialogActionType::OpenScreen, Screen::Statistics);
        }
        if (pointInRect(mx, my, l.buttons[3])) {
            return makeAction(DialogActionType::CloseToGame);
        }
        return {};
    }
    case Screen::CustomMode: {
        const CustomModeLayout l = makeCustomModeLayout(viewW, viewH);
        const bool shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
        for (int i = 0; i < 8; ++i) {
            if (pointInRect(mx, my, l.presetPills[i])) {
                customDraft_ = CustomLevelConfig::fromLevelData(
                    resolvePresetLevel(data, kCustomPresets[size_t(i)].handle));
                return {};
            }
        }
        const bool inScrollBody = !l.narrow || pointInRect(mx, my, l.bodyRect);
        for (int r = 0; inScrollBody && r < 7; ++r) {
            const StepperSpec& spec = kRuleSteppers[size_t(r)];
            const int step = (shift && spec.maxVal >= 10) ? spec.step * 5 : spec.step;
            if (pointInRect(mx, my, l.ruleMinus[r])) {
                customDraft_.*(spec.field) -= step;
                customDraft_.clamp();
                return {};
            }
            if (pointInRect(mx, my, l.rulePlus[r])) {
                customDraft_.*(spec.field) += step;
                customDraft_.clamp();
                return {};
            }
        }
        for (int r = 0; inScrollBody && r < 8; ++r) {
            const WeightStepperSpec& spec = kWeightSteppers[size_t(r)];
            const int step = shift ? spec.step * 5 : spec.step;
            if (pointInRect(mx, my, l.checkBtn[r])) {
                const bool next = !(customDraft_.*(spec.enableField));
                customDraft_.*(spec.enableField) = next;
                if (next && customDraft_.*(spec.field) == 0) {
                    customDraft_.*(spec.field) = 2;
                }
                customDraft_.clamp();
                return {};
            }
            if (pointInRect(mx, my, l.weightMinus[r])) {
                customDraft_.*(spec.field) -= step;
                customDraft_.clamp();
                if (customDraft_.*(spec.field) <= 0) {
                    customDraft_.*(spec.enableField) = false;
                }
                return {};
            }
            if (pointInRect(mx, my, l.weightPlus[r])) {
                customDraft_.*(spec.field) += step;
                customDraft_.clamp();
                if (customDraft_.*(spec.field) > 0) {
                    customDraft_.*(spec.enableField) = true;
                }
                return {};
            }
        }
        if (pointInRect(mx, my, l.resetBtn)) {
            customDraft_ = CustomLevelConfig{};
            customDraft_.clamp();
            return {};
        }
        if (pointInRect(mx, my, l.cancelBtn)) {
            return makeAction(DialogActionType::CloseToGame);
        }
        if (pointInRect(mx, my, l.applyBtn)) {
            customDraft_.clamp();
            DialogAction a = makeAction(DialogActionType::ApplyCustomMode);
            a.customConfig = customDraft_;
            return a;
        }
        return {};
    }
    case Screen::Tutorial: {
        const TutorialLayout l = makeTutorialLayout(viewW, viewH);
        if (pointInRect(mx, my, l.closeBtn)) {
            return makeAction(DialogActionType::CloseToGame);
        }
        if (pointInRect(mx, my, l.backBtn) && tutorialPage_ > 0) {
            --tutorialPage_;
            return {};
        }
        if (pointInRect(mx, my, l.nextBtn) && tutorialPage_ < 4) {
            ++tutorialPage_;
            return {};
        }
        if (pointInRect(mx, my, l.startBtn)) {
            const bool activeGame = data.game && data.game->moves() > 0 && !data.game->gameOver();
            return makeAction(activeGame ? DialogActionType::CloseToGame
                                         : DialogActionType::NewGame);
        }
        return {};
    }
    case Screen::Hint: {
        const bool hasImg = !data.hintImageKey.empty();
        // Checkbox and OK coordinates do not depend on whether an image is loaded.
        const HintLayout l = makeHintLayout(viewW, viewH, hasImg);
        if (pointInRect(mx, my, l.checkbox)) {
            hintDontShowAgain_ = !hintDontShowAgain_;
            return {};
        }
        if (pointInRect(mx, my, l.okBtn)) {
            return makeAction(DialogActionType::HintDismissed, Screen::Game,
                              0, hintDontShowAgain_);
        }
        return {};
    }
    case Screen::Confirm: {
        const ConfirmLayout l = makeConfirmLayout(viewW, viewH, confirmKind_);
        if (pointInRect(mx, my, l.okBtn)) {
            DialogAction a = makeAction(DialogActionType::ConfirmAccepted);
            a.confirmKind = confirmKind_;
            return a;
        }
        if (!l.singleButton && pointInRect(mx, my, l.cancelBtn)) {
            DialogAction a = makeAction(DialogActionType::ConfirmCancelled);
            a.confirmKind = confirmKind_;
            return a;
        }
        return {};
    }
    case Screen::PersonalLetter: {
        const SimpleCloseLayout l = makeSimpleCloseLayout(740.0f, 500.0f, viewW, viewH);
        if (pointInRect(mx, my, l.closeBtn)) return makeAction(DialogActionType::CloseToGame);
        return {};
    }
    case Screen::StrategyHints: {
        const SimpleCloseLayout l = makeSimpleCloseLayout(780.0f, 540.0f, viewW, viewH);
        if (pointInRect(mx, my, l.closeBtn)) return makeAction(DialogActionType::CloseToGame);
        return {};
    }
    case Screen::DetailedRules: {
        const SimpleCloseLayout l = makeSimpleCloseLayout(780.0f, 550.0f, viewW, viewH);
        if (pointInRect(mx, my, l.closeBtn)) return makeAction(DialogActionType::CloseToGame);
        return {};
    }
    case Screen::About: {
        const SimpleCloseLayout l = makeSimpleCloseLayout(560.0f, 380.0f, viewW, viewH);
        if (pointInRect(mx, my, l.closeBtn)) return makeAction(DialogActionType::CloseToGame);
        return {};
    }
    }
    return {};
}

// ---------- Keyboard Input ----------

DialogAction Dialogs::handleKey(Screen screen, SDL_Keycode key, SDL_Keymod mod,
                                const DialogViewData& data) {
    const bool enter = (key == SDLK_RETURN || key == SDLK_KP_ENTER);
    const bool ctrl = (mod & SDL_KMOD_CTRL) != 0;

    switch (screen) {
    case Screen::Game:
        return {};
    case Screen::Statistics:
        if (key == SDLK_ESCAPE || enter) return makeAction(DialogActionType::CloseToGame);
        if (key == SDLK_LEFT) statsTab_ = (statsTab_ + 2) % 3;
        else if (key == SDLK_RIGHT) statsTab_ = (statsTab_ + 1) % 3;
        else if (key == SDLK_1) statsTab_ = 0;
        else if (key == SDLK_2) statsTab_ = 1;
        else if (key == SDLK_3) statsTab_ = 2;
        return {};
    case Screen::Highscores:
        if (key == SDLK_ESCAPE || enter) return makeAction(DialogActionType::CloseToGame);
        return {};
    case Screen::NameEntry:
        if (key == SDLK_BACKSPACE) {
            if (ctrl) {
                nameInput_.clear();
            } else {
                while (!nameInput_.empty() &&
                       (static_cast<uint8_t>(nameInput_.back()) & 0xC0u) == 0x80u) {
                    nameInput_.pop_back();
                }
                if (!nameInput_.empty()) nameInput_.pop_back();
            }
            return {};
        }
        if (ctrl && key == SDLK_U) {
            nameInput_.clear();
            return {};
        }
        if (enter) {
            return makeAction(DialogActionType::SubmitHighscoreName,
                              Screen::Highscores, data.pendingMode, false,
                              buildSubmittedName(nameInput_));
        }
        if (key == SDLK_ESCAPE) {
            return makeAction(DialogActionType::SkipHighscoreName);
        }
        return {};
    case Screen::GameOver:
        if (key == SDLK_ESCAPE) return makeAction(DialogActionType::CloseToGame);
        if (enter) return makeAction(DialogActionType::NewGame);
        return {};
    case Screen::CustomMode:
        if (key == SDLK_ESCAPE) return makeAction(DialogActionType::CloseToGame);
        if (enter) {
            customDraft_.clamp();
            DialogAction a = makeAction(DialogActionType::ApplyCustomMode);
            a.customConfig = customDraft_;
            return a;
        }
        return {};
    case Screen::Tutorial:
        if (key == SDLK_ESCAPE) return makeAction(DialogActionType::CloseToGame);
        if (key == SDLK_LEFT) {
            tutorialPage_ = std::max(0, tutorialPage_ - 1);
            return {};
        }
        if (key == SDLK_RIGHT || key == SDLK_SPACE) {
            tutorialPage_ = std::min(4, tutorialPage_ + 1);
            return {};
        }
        if (enter) {
            if (tutorialPage_ < 4) {
                ++tutorialPage_;
                return {};
            }
            const bool activeGame = data.game && data.game->moves() > 0 && !data.game->gameOver();
            return makeAction(activeGame ? DialogActionType::CloseToGame
                                         : DialogActionType::NewGame);
        }
        return {};
    case Screen::Hint:
        if (key == SDLK_SPACE) {
            hintDontShowAgain_ = !hintDontShowAgain_;
            return {};
        }
        if (key == SDLK_ESCAPE || enter) {
            return makeAction(DialogActionType::HintDismissed, Screen::Game,
                              0, hintDontShowAgain_);
        }
        return {};
    case Screen::Confirm:
        if (enter) {
            DialogAction a = makeAction(DialogActionType::ConfirmAccepted);
            a.confirmKind = confirmKind_;
            return a;
        }
        if (key == SDLK_ESCAPE) {
            DialogAction a = makeAction(
                (confirmKind_ == ConfirmKind::ResumeNotice)
                    ? DialogActionType::ConfirmAccepted
                    : DialogActionType::ConfirmCancelled);
            a.confirmKind = confirmKind_;
            return a;
        }
        return {};
    case Screen::PersonalLetter:
    case Screen::StrategyHints:
    case Screen::DetailedRules:
    case Screen::About:
        if (key == SDLK_ESCAPE || enter) return makeAction(DialogActionType::CloseToGame);
        return {};
    }
    return {};
}

// ---------- Text Input ----------

void Dialogs::handleTextInput(Screen screen, const char* text) {
    if (screen != Screen::NameEntry || !text) return;

    auto utf8Count = [](const std::string& s) {
        size_t n = 0;
        for (unsigned char c : s) {
            if ((c & 0xC0u) != 0x80u) ++n;
        }
        return n;
    };

    const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
    while (*p) {
        const unsigned char b = *p;
        if (b < 0x20u || b == 0x7Fu) {
            ++p;
            continue;
        }
        size_t seqLen = 0;
        if (b < 0x80u) {
            seqLen = 1;
        } else if (b >= 0xC2u && b <= 0xDFu) {
            seqLen = 2;
        } else if (b >= 0xE0u && b <= 0xEFu) {
            seqLen = 3;
        } else if (b >= 0xF0u && b <= 0xF4u) {
            seqLen = 4;
        } else {
            ++p;
            continue;
        }

        bool validSeq = true;
        for (size_t i = 1; i < seqLen; ++i) {
            if (p[i] == 0 || (p[i] & 0xC0u) != 0x80u) {
                validSeq = false;
                break;
            }
        }
        if (!validSeq) {
            ++p;
            continue;
        }

        if (utf8Count(nameInput_) >= 24 || nameInput_.size() + seqLen > 48) {
            break;
        }
        nameInput_.append(reinterpret_cast<const char*>(p), seqLen);
        p += seqLen;
    }
}
