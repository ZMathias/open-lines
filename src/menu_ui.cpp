#include "menu_ui.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <utility>

namespace {

constexpr float kSepRowH = 8.0f;
constexpr float kPanelPadX = 4.0f;
constexpr float kPanelPadY = 4.0f;
constexpr float kViewportMargin = 2.0f;
constexpr float kGutterW = 24.0f;
constexpr float kPi = 3.14159265358979323846f;

enum class CheckKind {
    None,
    Check,
    RadioExact,
    RadioApprox
};

float measureText(UiDraw& ui, const std::string& text, int size) {
    if (text.empty()) return 0.0f;
    const float w = ui.textWidth(text, size);
    if (w > 0.0f) return w;
    // Fallback for fontless headless runs so layout/hitboxes keep realistic geometry.
    return float(text.size()) * float(size) * 0.56f;
}

SDL_FColor toFColor(SDL_Color c) {
    return SDL_FColor{
        float(c.r) / 255.0f,
        float(c.g) / 255.0f,
        float(c.b) / 255.0f,
        float(c.a) / 255.0f
    };
}

void fillDisc(SDL_Renderer* renderer, float cx, float cy, float radius, SDL_Color color) {
    if (!renderer || radius <= 0.0f) return;
    constexpr int kSegs = 18;
    std::array<SDL_Vertex, kSegs + 2> verts{};
    std::array<int, kSegs * 3> indices{};
    const SDL_FColor fc = toFColor(color);
    verts[0].position = SDL_FPoint{cx, cy};
    verts[0].color = fc;
    for (int i = 0; i <= kSegs; ++i) {
        const float angle = (2.0f * kPi * float(i)) / float(kSegs);
        verts[i + 1].position = SDL_FPoint{
            cx + std::cos(angle) * radius,
            cy + std::sin(angle) * radius
        };
        verts[i + 1].color = fc;
    }
    for (int i = 0; i < kSegs; ++i) {
        indices[i * 3 + 0] = 0;
        indices[i * 3 + 1] = i + 1;
        indices[i * 3 + 2] = i + 2;
    }
    SDL_RenderGeometry(renderer, nullptr, verts.data(), int(verts.size()),
                       indices.data(), int(indices.size()));
}

void strokeRing(SDL_Renderer* renderer, float cx, float cy,
                float innerR, float outerR, SDL_Color color) {
    if (!renderer || outerR <= innerR) return;
    constexpr int kSegs = 20;
    std::array<SDL_Vertex, (kSegs + 1) * 2> verts{};
    std::array<int, kSegs * 6> indices{};
    const SDL_FColor fc = toFColor(color);
    for (int i = 0; i <= kSegs; ++i) {
        const float angle = (2.0f * kPi * float(i)) / float(kSegs);
        const float ca = std::cos(angle);
        const float sa = std::sin(angle);
        verts[i * 2 + 0].position = SDL_FPoint{cx + ca * innerR, cy + sa * innerR};
        verts[i * 2 + 0].color = fc;
        verts[i * 2 + 1].position = SDL_FPoint{cx + ca * outerR, cy + sa * outerR};
        verts[i * 2 + 1].color = fc;
    }
    for (int i = 0; i < kSegs; ++i) {
        const int a = i * 2;
        const int b = a + 1;
        const int c = (i + 1) * 2;
        const int d = c + 1;
        indices[i * 6 + 0] = a;
        indices[i * 6 + 1] = b;
        indices[i * 6 + 2] = c;
        indices[i * 6 + 3] = b;
        indices[i * 6 + 4] = d;
        indices[i * 6 + 5] = c;
    }
    SDL_RenderGeometry(renderer, nullptr, verts.data(), int(verts.size()),
                       indices.data(), int(indices.size()));
}

void drawThickSegment(SDL_Renderer* renderer, float x0, float y0, float x1, float y1,
                      float halfWidth, SDL_Color color) {
    if (!renderer) return;
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len = std::hypot(dx, dy);
    if (len < 1e-4f) return;
    const float nx = (-dy / len) * halfWidth;
    const float ny = (dx / len) * halfWidth;
    const SDL_FColor fc = toFColor(color);
    SDL_Vertex v[4] = {};
    v[0].position = SDL_FPoint{x0 + nx, y0 + ny};
    v[1].position = SDL_FPoint{x0 - nx, y0 - ny};
    v[2].position = SDL_FPoint{x1 - nx, y1 - ny};
    v[3].position = SDL_FPoint{x1 + nx, y1 + ny};
    for (auto& vert : v) vert.color = fc;
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(renderer, nullptr, v, 4, idx, 6);
}

void drawCheckGlyph(SDL_Renderer* renderer, float cx, float cy, SDL_Color color) {
    const float x0 = cx - 3.7f;
    const float y0 = cy + 0.2f;
    const float x1 = cx - 1.0f;
    const float y1 = cy + 3.0f;
    const float x2 = cx + 4.1f;
    const float y2 = cy - 2.9f;
    constexpr float hw = 0.85f;
    drawThickSegment(renderer, x0, y0, x1, y1, hw, color);
    drawThickSegment(renderer, x1, y1, x2, y2, hw, color);
    fillDisc(renderer, x0, y0, hw, color);
    fillDisc(renderer, x1, y1, hw, color);
    fillDisc(renderer, x2, y2, hw, color);
}

void drawChevronGlyph(SDL_Renderer* renderer, float cx, float cy, SDL_Color color) {
    const float x0 = cx - 1.8f;
    const float y0 = cy - 3.4f;
    const float x1 = cx + 2.1f;
    const float y1 = cy;
    const float x2 = cx - 1.8f;
    const float y2 = cy + 3.4f;
    constexpr float hw = 0.78f;
    drawThickSegment(renderer, x0, y0, x1, y1, hw, color);
    drawThickSegment(renderer, x1, y1, x2, y2, hw, color);
    fillDisc(renderer, x1, y1, hw, color);
}

CheckKind evalVolumePreset(bool on, float vol, int presetPct) {
    const float clamped = std::clamp(vol, 0.0f, 1.0f);
    const int actualPct = int(std::lround(clamped * 100.0f));
    const bool isOff = !on || actualPct <= 0;
    if (presetPct == 0) {
        return isOff ? CheckKind::RadioExact : CheckKind::None;
    }
    if (isOff) return CheckKind::None;

    if (std::abs(actualPct - presetPct) <= 3) {
        return CheckKind::RadioExact;
    }

    static constexpr int kPresets[4] = {25, 50, 75, 100};
    int bestPreset = 25;
    int bestDist = std::abs(actualPct - 25);
    for (int p : kPresets) {
        const int d = std::abs(actualPct - p);
        if (d < bestDist) {
            bestDist = d;
            bestPreset = p;
        }
    }
    return (presetPct == bestPreset) ? CheckKind::RadioApprox : CheckKind::None;
}

CheckKind entryCheckKind(const MenuEntry& entry, const MenuCheckState& state) {
    const int id = entry.id;
    if (id == MenuResumeOnStartup) return state.autosave ? CheckKind::Check : CheckKind::None;
    if (id == MenuShowHints) return state.showHints ? CheckKind::Check : CheckKind::None;
    if (id == MenuFullscreen) return state.fullscreen ? CheckKind::Check : CheckKind::None;
    if (id == MenuPathPreview) return state.pathPreview ? CheckKind::Check : CheckKind::None;
    if (id == MenuColorblind) return state.colorblind ? CheckKind::Check : CheckKind::None;
    if (id == MenuReducedMotion) return state.reducedMotion ? CheckKind::Check : CheckKind::None;
    if (id == MenuSfxToggle) return state.sfxOn ? CheckKind::Check : CheckKind::None;
    if (id == MenuMusicToggle) return state.musicOn ? CheckKind::Check : CheckKind::None;

    if (id >= MenuModeBase && id <= MenuModeBase + 7) {
        const int mode = modeForMenuIndex(id - MenuModeBase);
        return (state.selectedModeHandle == mode) ? CheckKind::RadioExact : CheckKind::None;
    }

    const int pref = (state.preferredSet >= 0 && state.preferredSet <= 3) ? state.preferredSet : 0;
    if (id == MenuSizeAuto) return pref == 0 ? CheckKind::RadioExact : CheckKind::None;
    if (id == MenuSize1) return pref == 1 ? CheckKind::RadioExact : CheckKind::None;
    if (id == MenuSize2) return pref == 2 ? CheckKind::RadioExact : CheckKind::None;
    if (id == MenuSize3) return pref == 3 ? CheckKind::RadioExact : CheckKind::None;

    if (id >= MenuAssetPackBase && id <= MenuAssetPackMax) {
        return ((id - MenuAssetPackBase) == state.selectedAssetPack)
            ? CheckKind::RadioExact
            : CheckKind::None;
    }

    if (id >= MenuSfxPctBase && id <= MenuSfxPctBase + 100) {
        return evalVolumePreset(state.sfxOn, state.sfxVolume, id - MenuSfxPctBase);
    }
    if (id >= MenuMusicPctBase && id <= MenuMusicPctBase + 100) {
        return evalVolumePreset(state.musicOn, state.musicVolume, id - MenuMusicPctBase);
    }
    return CheckKind::None;
}

std::string entrySecondaryTag(const MenuEntry& entry, const MenuCheckState& state) {
    const std::string sc = MenuBar::shortcutLabel(entry.label);
    if (!sc.empty()) return sc;

    if (entry.id == MenuSizeAuto && state.preferredSet == 0 &&
        state.activeSizeSet >= 1 && state.activeSizeSet <= 3) {
        return "Set " + std::to_string(state.activeSizeSet);
    }
    if (!entry.children.empty()) {
        if (entry.label == "Graphics Size") {
            if (state.preferredSet == 1) return "Set 1";
            if (state.preferredSet == 2) return "Set 2";
            if (state.preferredSet == 3) return "Set 3";
            return "Auto";
        }
        if (entry.label == "Asset Pack") {
            if (state.selectedAssetPack >= 0 &&
                state.selectedAssetPack < int(state.assetPackLabels.size())) {
                const std::string& lbl = state.assetPackLabels[size_t(state.selectedAssetPack)];
                if (lbl.find("(4x)") != std::string::npos) return "4x";
                if (lbl.find("(2x)") != std::string::npos) return "2x";
                if (lbl.find("(1x)") != std::string::npos) return "1x";
                return lbl;
            }
            return "1x";
        }
        if (entry.label == "Sound Volume") {
            const int pct = int(std::lround(std::clamp(state.sfxVolume, 0.0f, 1.0f) * 100.0f));
            return (!state.sfxOn || pct <= 0) ? "Off" : (std::to_string(pct) + "%");
        }
        if (entry.label == "Music Volume") {
            const int pct = int(std::lround(std::clamp(state.musicVolume, 0.0f, 1.0f) * 100.0f));
            return (!state.musicOn || pct <= 0) ? "Off" : (std::to_string(pct) + "%");
        }
    }
    return {};
}

std::vector<MenuEntry> makeMenuModel() {
    return {
        {"&Game", 0, {
            {"New Game\tCtrl+N", MenuNewGame},
            {"Undo\tCtrl+Z", MenuUndo, {}, false},
            {"-", 0},
            {"Resume Last Game on Startup", MenuResumeOnStartup},
            {"-", 0},
            {"Statistics", MenuStatistics},
            {"Highscores", MenuHighscores},
            {"-", 0},
            {"Quit\tCtrl+Q", MenuQuit},
        }},
        {"Game &Settings", 0, {
            {"Kids", MenuModeBase + 0},
            {"Easy", MenuModeBase + 1},
            {"Regular", MenuModeBase + 2},
            {"Regular Light Edition", MenuModeBase + 3},
            {"Difficult", MenuModeBase + 4},
            {"Pro", MenuModeBase + 5},
            {"-", 0},
            {"Custom", MenuModeBase + 6},
            {"Time Based", MenuModeBase + 7},
            {"-", 0},
            {"Adjust Custom Game Mode...", MenuAdjustCustom},
            {"-", 0},
            {"Show Hints During Game", MenuShowHints},
        }},
        {"St&yle", 0, {
            {"Graphics Size", 0, {
                {"Auto (Fit Display)", MenuSizeAuto},
                {"Small (Set 1)", MenuSize1},
                {"Medium (Set 2)", MenuSize2},
                {"Large (Set 3)", MenuSize3},
            }},
            {"Asset Pack", 0, {}},
            {"-", 0},
            {"Fullscreen\tF11", MenuFullscreen},
            {"Path Preview", MenuPathPreview},
            {"Colorblind Symbols", MenuColorblind},
            {"Reduced Motion", MenuReducedMotion},
        }},
        {"S&ound", 0, {
            {"Sound Effects", MenuSfxToggle},
            {"Music", MenuMusicToggle},
            {"-", 0},
            {"Sound Volume", 0, {
                {"Off", MenuSfxPctBase + 0},
                {"25%", MenuSfxPctBase + 25},
                {"50%", MenuSfxPctBase + 50},
                {"75%", MenuSfxPctBase + 75},
                {"100%", MenuSfxPctBase + 100},
            }},
            {"Music Volume", 0, {
                {"Off", MenuMusicPctBase + 0},
                {"25%", MenuMusicPctBase + 25},
                {"50%", MenuMusicPctBase + 50},
                {"75%", MenuMusicPctBase + 75},
                {"100%", MenuMusicPctBase + 100},
            }},
        }},
        {"&Help", 0, {
            {"How To Play\tF1", MenuHowToPlay},
            {"Strategy Hints", MenuStrategyHints},
            {"Detailed Rules", MenuDetailedRules},
            {"-", 0},
            {"Personal Letter", MenuPersonalLetter, {}, false},
            {"About Arcade Lines", MenuAbout},
        }},
    };
}

int nextSelectableEntry(const std::vector<MenuEntry>& entries, int curIdx, int delta) {
    const int n = int(entries.size());
    if (n <= 0) return -1;
    int idx = (curIdx < 0 || curIdx >= n) ? (delta >= 0 ? 0 : n - 1) : ((curIdx + delta + n) % n);
    for (int step = 0; step < n; ++step) {
        const MenuEntry& e = entries[size_t(idx)];
        if (e.label != "-" && e.enabled) return idx;
        idx = (idx + (delta >= 0 ? 1 : -1) + n) % n;
    }
    return -1;
}

void syncEntryTree(std::vector<MenuEntry>& entries, const MenuCheckState& state) {
    for (MenuEntry& e : entries) {
        if (e.id == MenuUndo) {
            e.enabled = state.canUndo;
        } else if (e.id == MenuPersonalLetter) {
            e.enabled = state.personalLetterUnlocked;
        } else if (e.label == "Asset Pack") {
            e.children.clear();
            const int maxCount = (MenuAssetPackMax - MenuAssetPackBase) + 1;
            const int count = std::min(int(state.assetPackLabels.size()), maxCount);
            if (count <= 0) {
                e.children.emplace_back("Original (1x)", 0, std::vector<MenuEntry>{}, false);
            } else {
                for (int i = 0; i < count; ++i) {
                    e.children.emplace_back(state.assetPackLabels[size_t(i)],
                                            MenuAssetPackBase + i);
                }
            }
            continue;
        }
        if (!e.children.empty()) {
            syncEntryTree(e.children, state);
        }
    }
}

int topmostPanelAt(const MenuLayout& layout, float x, float y) {
    for (int d = int(layout.panels.size()) - 1; d >= 0; --d) {
        if (pointInRect(x, y, layout.panels[d])) return d;
    }
    return -1;
}

} // namespace

MenuBar::MenuBar() : model_(makeMenuModel()) {}

std::string MenuBar::displayLabel(const std::string& label) {
    std::string out;
    out.reserve(label.size());
    for (char c : label) {
        if (c == '\t') break;
        if (c == '&') continue;
        out.push_back(c);
    }
    return out;
}

std::string MenuBar::shortcutLabel(const std::string& label) {
    const size_t tab = label.find('\t');
    return tab == std::string::npos ? std::string() : label.substr(tab + 1);
}

char MenuBar::mnemonicChar(const std::string& label) {
    for (size_t i = 0; i + 1 < label.size(); ++i) {
        if (label[i] == '\t') break;
        if (label[i] == '&' && label[i + 1] != '&') {
            return char(std::tolower(static_cast<unsigned char>(label[i + 1])));
        }
    }
    const std::string disp = displayLabel(label);
    return disp.empty() ? '\0' : char(std::tolower(static_cast<unsigned char>(disp[0])));
}

void MenuBar::syncState(const MenuCheckState& state) {
    syncEntryTree(model_, state);
}

void MenuBar::layoutTopBar(UiDraw& ui, int logicalW) {
    topRects_.clear();
    const float minX = 8.0f;
    const float maxRight = std::max(minX + 40.0f, float(logicalW) - 8.0f);
    const float availW = maxRight - minX;
    const int n = int(model_.size());
    if (n == 0) return;

    std::vector<float> textWidths(size_t(n), 0.0f);
    float totalTextW = 0.0f;
    for (int i = 0; i < n; ++i) {
        textWidths[size_t(i)] = measureText(ui, displayLabel(model_[size_t(i)].label), MENU_FONT);
        totalTextW += textWidths[size_t(i)];
    }

    constexpr float kNaturalGap = 3.0f;
    const float naturalW = totalTextW + float(n) * (MENU_SIDE_PAD * 2.0f) + float(n - 1) * kNaturalGap;
    float sidePad = MENU_SIDE_PAD;
    float gap = kNaturalGap;
    if (naturalW > availW) {
        const float extra = std::max(0.0f, availW - totalTextW);
        const float slots = float(n) * 2.0f + float(n - 1) * 0.3f;
        sidePad = std::max(4.0f, extra / slots);
        gap = std::max(1.0f, sidePad * 0.3f);
    }

    float x = minX;
    for (int i = 0; i < n; ++i) {
        const float w = textWidths[size_t(i)] + sidePad * 2.0f;
        topRects_.push_back(SDL_FRect{x, 0.0f, w, float(MENU_BAR_H)});
        x += w + gap;
    }
}

MenuLayout MenuBar::buildLayout(UiDraw& ui, int logicalW, int logicalH,
                                const MenuCheckState& state) {
    MenuLayout out;
    if (menuPath_.empty() || model_.empty()) return out;
    layoutTopBar(ui, logicalW);
    if (topRects_.empty()) return out;

    const int top = menuPath_[0];
    if (top < 0 || top >= int(model_.size()) || top >= int(topRects_.size())) {
        return out;
    }

    const float minX = kViewportMargin;
    const float maxRight = std::max(minX + 60.0f, float(logicalW) - kViewportMargin);
    const float minY = float(MENU_BAR_H);
    const float maxBottom = std::max(minY + 24.0f, float(logicalH) - kViewportMargin);
    const float maxPanelW = std::max(60.0f, maxRight - minX);
    const float availH = std::max(24.0f, maxBottom - minY);

    const std::vector<MenuEntry>* items = &model_[top].children;
    std::vector<int> prefix = {top};
    float x = topRects_[top].x;
    float y = minY;

    for (int depth = 0; !items->empty(); ++depth) {
        float w = 144.0f;
        float naturalH = kPanelPadY * 2.0f;
        for (const MenuEntry& e : *items) {
            if (e.label == "-") {
                naturalH += kSepRowH;
                continue;
            }
            naturalH += MENU_ROW_H;
            float iw = kGutterW + measureText(ui, displayLabel(e.label), MENU_FONT) + 22.0f;
            const std::string tag = entrySecondaryTag(e, state);
            if (!e.children.empty()) {
                iw += 18.0f;
                if (!tag.empty()) iw += measureText(ui, tag, std::max(9, MENU_FONT - 2)) + 10.0f;
            } else if (!tag.empty()) {
                iw += measureText(ui, tag, std::max(9, MENU_FONT - 1)) + 18.0f;
            }
            w = std::max(w, iw);
        }
        w = std::min(w, maxPanelW);

        const float scaleY = (naturalH > availH) ? (availH / naturalH) : 1.0f;
        const float padY = kPanelPadY * scaleY;
        const float h = std::min(availH, naturalH);

        if (depth == 0) {
            if (x + w > maxRight) x = std::max(minX, maxRight - w);
            if (x < minX) x = minX;
        } else {
            const SDL_FRect& parentPanel = out.panels.back();
            const float rightX = parentPanel.x + parentPanel.w - 3.0f;
            const float leftX = parentPanel.x - w + 3.0f;
            if (rightX + w <= maxRight) {
                x = rightX;
            } else if (leftX >= minX) {
                x = leftX;
            } else {
                x = std::clamp(rightX, minX, std::max(minX, maxRight - w));
            }
        }

        if (y + h > maxBottom) y = std::max(minY, maxBottom - h);
        if (y < minY) y = minY;

        const SDL_FRect panel{x, y, w, h};
        out.panels.push_back(panel);

        float rowY = y + padY;
        for (int i = 0; i < int(items->size()); ++i) {
            const MenuEntry& e = (*items)[i];
            const float rowH = ((e.label == "-") ? kSepRowH : MENU_ROW_H) * scaleY;
            MenuHit hit;
            hit.rect = SDL_FRect{x + kPanelPadX, rowY, std::max(1.0f, w - kPanelPadX * 2.0f), rowH};
            hit.path = prefix;
            hit.path.push_back(i);
            hit.entry = &e;
            hit.depth = depth;
            out.hits.push_back(hit);
            rowY += rowH;
        }

        if (depth + 1 >= int(menuPath_.size())) break;
        const int sel = menuPath_[depth + 1];
        if (sel < 0 || sel >= int(items->size())) break;
        const MenuEntry& parent = (*items)[sel];
        if (parent.children.empty() || !parent.enabled) break;

        SDL_FRect parentRect{};
        for (const MenuHit& hit : out.hits) {
            if (hit.depth == depth && hit.path.back() == sel) {
                parentRect = hit.rect;
                break;
            }
        }
        y = parentRect.y - padY;
        items = &parent.children;
        prefix.push_back(sel);
    }
    return out;
}

void MenuBar::draw(UiDraw& ui, int logicalW, int logicalH,
                   float mouseX, float mouseY,
                   const MenuCheckState& state,
                   const std::string& rightStatus) {
    SDL_Renderer* renderer = ui.renderer();
    if (!renderer) return;

    syncState(state);
    layoutTopBar(ui, logicalW);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    const float vw = float(std::max(1, logicalW));
    const float barH = float(MENU_BAR_H);

    // Top glass ribbon surface.
    ui.drawGradientRect(0.0f, 0.0f, vw, barH,
                        SDL_Color{18, 28, 46, 248},
                        SDL_Color{10, 16, 28, 252});
    SDL_SetRenderDrawColor(renderer, 120, 168, 226, 36);
    SDL_RenderLine(renderer, 0.0f, 0.0f, vw, 0.0f);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 16);
    SDL_RenderLine(renderer, 0.0f, barH - 2.0f, vw, barH - 2.0f);
    SDL_SetRenderDrawColor(renderer, 66, 106, 158, 225);
    SDL_RenderLine(renderer, 0.0f, barH - 1.0f, vw, barH - 1.0f);

    const float labelH = ui.lineHeight(MENU_FONT);
    const float topLabelY = (barH - labelH) * 0.5f - 0.5f;

    float lastTabRight = 8.0f;
    for (int i = 0; i < int(model_.size()) && i < int(topRects_.size()); ++i) {
        const SDL_FRect& r = topRects_[i];
        lastTabRight = std::max(lastTabRight, r.x + r.w);
        const bool open = !menuPath_.empty() && menuPath_[0] == i;
        const bool hover = pointInRect(mouseX, mouseY, r);

        if (open || hover) {
            const SDL_FRect pill{r.x + 1.0f, 3.0f, std::max(4.0f, r.w - 2.0f), barH - 6.0f};
            if (open) {
                ui.drawGradientRect(pill.x, pill.y, pill.w, pill.h,
                                    SDL_Color{46, 102, 174, 246},
                                    SDL_Color{26, 58, 106, 248});
                SDL_SetRenderDrawColor(renderer, 114, 180, 248, 242);
            } else {
                ui.drawGradientRect(pill.x, pill.y, pill.w, pill.h,
                                    SDL_Color{34, 56, 88, 236},
                                    SDL_Color{20, 34, 56, 242});
                SDL_SetRenderDrawColor(renderer, 88, 142, 210, 210);
            }
            SDL_RenderRect(renderer, &pill);
            SDL_SetRenderDrawColor(renderer, 195, 228, 255, open ? 65 : 34);
            SDL_RenderLine(renderer, pill.x + 1.0f, pill.y + 1.0f,
                           pill.x + pill.w - 1.0f, pill.y + 1.0f);

            const SDL_FRect accent{pill.x + 3.0f, pill.y + pill.h - 2.0f,
                                   std::max(1.0f, pill.w - 6.0f), 2.0f};
            SDL_SetRenderDrawColor(renderer,
                                   open ? 124 : 96,
                                   open ? 204 : 168,
                                   open ? 255 : 238,
                                   open ? 255 : 190);
            SDL_RenderFillRect(renderer, &accent);
        }

        const SDL_Color textColor = open ? SDL_Color{252, 254, 255, 255}
                                  : hover ? SDL_Color{238, 246, 255, 255}
                                          : SDL_Color{206, 220, 238, 255};
        ui.drawText(displayLabel(model_[i].label), r.x + r.w * 0.5f, topLabelY,
                    MENU_FONT, textColor, 1);
    }

    if (!rightStatus.empty()) {
        constexpr int kStatusFont = 10;
        const float sw = measureText(ui, rightStatus, kStatusFont);
        const float avail = vw - 8.0f - (lastTabRight + 12.0f);
        if (sw + 14.0f <= avail) {
            const float pillW = sw + 14.0f;
            const float pillH = 20.0f;
            const SDL_FRect pill{vw - 8.0f - pillW, (barH - pillH) * 0.5f, pillW, pillH};
            ui.drawGradientRect(pill.x, pill.y, pill.w, pill.h,
                                SDL_Color{20, 31, 50, 200},
                                SDL_Color{13, 21, 34, 210});
            SDL_SetRenderDrawColor(renderer, 66, 98, 142, 165);
            SDL_RenderRect(renderer, &pill);
            const float sy = pill.y + (pill.h - ui.lineHeight(kStatusFont)) * 0.5f - 0.5f;
            ui.drawText(rightStatus, pill.x + pill.w * 0.5f, sy, kStatusFont,
                        SDL_Color{164, 190, 222, 255}, 1);
        } else if (sw <= avail) {
            const float sy = (barH - ui.lineHeight(kStatusFont)) * 0.5f - 0.5f;
            ui.drawText(rightStatus, vw - 8.0f, sy, kStatusFont,
                        SDL_Color{150, 176, 208, 240}, 2);
        }
    }

    if (menuPath_.empty()) return;

    const MenuLayout layout = buildLayout(ui, logicalW, logicalH, state);
    if (layout.panels.empty()) return;

    const int topPanelUnderMouse = topmostPanelAt(layout, mouseX, mouseY);
    const int tagFont = std::max(9, MENU_FONT - 1);
    const int subTagFont = std::max(9, MENU_FONT - 2);

    for (int depth = 0; depth < int(layout.panels.size()); ++depth) {
        const SDL_FRect& p = layout.panels[depth];

        // Soft layered glass shadow.
        SDL_FRect shadowFar{p.x + 5.0f, p.y + 7.0f, p.w, p.h};
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 72);
        SDL_RenderFillRect(renderer, &shadowFar);
        SDL_FRect shadowNear{p.x + 2.0f, p.y + 3.0f, p.w, p.h};
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 118);
        SDL_RenderFillRect(renderer, &shadowNear);

        // Glass gradient panel.
        ui.drawGradientRect(p.x, p.y, p.w, p.h,
                            SDL_Color{22, 34, 54, 248},
                            SDL_Color{11, 18, 32, 252});
        SDL_SetRenderDrawColor(renderer, 78, 124, 184, 238);
        SDL_RenderRect(renderer, &p);

        SDL_FRect inner{p.x + 1.0f, p.y + 1.0f,
                        std::max(1.0f, p.w - 2.0f), std::max(1.0f, p.h - 2.0f)};
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 24);
        SDL_RenderRect(renderer, &inner);
        SDL_SetRenderDrawColor(renderer, 148, 202, 255, 42);
        SDL_RenderLine(renderer, inner.x, inner.y, inner.x + inner.w - 1.0f, inner.y);

        for (const MenuHit& hit : layout.hits) {
            if (hit.depth != depth) continue;
            const MenuEntry& e = *hit.entry;
            const SDL_FRect& r = hit.rect;

            if (e.label == "-") {
                const float ly = r.y + r.h * 0.5f;
                SDL_SetRenderDrawColor(renderer, 66, 94, 132, 165);
                SDL_RenderLine(renderer, r.x + 8.0f, ly, r.x + r.w - 8.0f, ly);
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 14);
                SDL_RenderLine(renderer, r.x + 8.0f, ly + 1.0f, r.x + r.w - 8.0f, ly + 1.0f);
                continue;
            }

            const bool hover = e.enabled &&
                               (topPanelUnderMouse == depth) &&
                               pointInRect(mouseX, mouseY, r);
            const bool activeBranch = e.enabled &&
                                      (depth + 1 < int(menuPath_.size())) &&
                                      (menuPath_[depth + 1] == hit.path.back());

            if (hover) {
                ui.drawGradientRect(r.x, r.y, r.w, r.h,
                                    SDL_Color{46, 102, 174, 245},
                                    SDL_Color{28, 66, 124, 248});
                SDL_SetRenderDrawColor(renderer, 112, 178, 248, 225);
                SDL_RenderRect(renderer, &r);
                SDL_FRect bar{r.x + 1.0f, r.y + 3.0f, 2.0f, std::max(1.0f, r.h - 6.0f)};
                SDL_SetRenderDrawColor(renderer, 134, 210, 255, 255);
                SDL_RenderFillRect(renderer, &bar);
            } else if (activeBranch) {
                ui.drawGradientRect(r.x, r.y, r.w, r.h,
                                    SDL_Color{30, 62, 108, 228},
                                    SDL_Color{22, 46, 84, 232});
                SDL_SetRenderDrawColor(renderer, 84, 140, 210, 190);
                SDL_RenderRect(renderer, &r);
            }

            const SDL_Color textColor = !e.enabled ? SDL_Color{102, 114, 132, 255}
                                      : hover ? SDL_Color{252, 254, 255, 255}
                                      : activeBranch ? SDL_Color{236, 245, 255, 255}
                                                     : SDL_Color{214, 226, 242, 255};

            const CheckKind chk = entryCheckKind(e, state);
            if (chk != CheckKind::None) {
                const float cx = r.x + 12.0f;
                const float cy = r.y + r.h * 0.5f;
                const SDL_Color glyphColor = !e.enabled ? SDL_Color{96, 108, 126, 200}
                                           : hover ? SDL_Color{255, 255, 255, 255}
                                                   : SDL_Color{132, 212, 255, 255};
                if (chk == CheckKind::Check) {
                    drawCheckGlyph(renderer, cx, cy, glyphColor);
                } else if (chk == CheckKind::RadioExact) {
                    const SDL_Color haloColor = hover ? SDL_Color{255, 255, 255, 44}
                                                      : SDL_Color{110, 195, 255, 52};
                    const SDL_Color ringColor = !e.enabled ? SDL_Color{96, 108, 126, 175}
                                              : hover ? SDL_Color{232, 246, 255, 220}
                                                      : SDL_Color{96, 172, 245, 195};
                    fillDisc(renderer, cx, cy, 5.0f, haloColor);
                    strokeRing(renderer, cx, cy, 3.6f, 4.5f, ringColor);
                    fillDisc(renderer, cx, cy, 2.4f, glyphColor);
                } else if (chk == CheckKind::RadioApprox) {
                    const SDL_Color ringColor = !e.enabled ? SDL_Color{96, 108, 126, 175}
                                              : hover ? SDL_Color{245, 250, 255, 240}
                                                      : SDL_Color{116, 188, 246, 215};
                    strokeRing(renderer, cx, cy, 2.6f, 4.0f, ringColor);
                }
            }

            const float textY = r.y + (r.h - labelH) * 0.5f - 0.5f;
            ui.drawText(displayLabel(e.label), r.x + kGutterW, textY, MENU_FONT, textColor);

            const std::string tag = entrySecondaryTag(e, state);
            if (!e.children.empty()) {
                drawChevronGlyph(renderer, r.x + r.w - 10.0f, r.y + r.h * 0.5f, textColor);
                if (!tag.empty()) {
                    const float subY = r.y + (r.h - ui.lineHeight(subTagFont)) * 0.5f - 0.5f;
                    const SDL_Color subColor = !e.enabled ? SDL_Color{82, 92, 108, 255}
                                             : hover ? SDL_Color{225, 238, 255, 248}
                                                     : SDL_Color{140, 164, 196, 235};
                    ui.drawText(tag, r.x + r.w - 20.0f, subY, subTagFont, subColor, 2);
                }
            } else if (!tag.empty()) {
                const float subY = r.y + (r.h - ui.lineHeight(tagFont)) * 0.5f - 0.5f;
                const SDL_Color subColor = !e.enabled ? SDL_Color{82, 92, 108, 255}
                                         : hover ? SDL_Color{225, 238, 255, 250}
                                                 : SDL_Color{138, 156, 184, 238};
                ui.drawText(tag, r.x + r.w - 9.0f, subY, tagFont, subColor, 2);
            }
        }
    }
}

void MenuBar::handleMotion(UiDraw& ui, int logicalW, int logicalH,
                           float mouseX, float mouseY,
                           const MenuCheckState& state) {
    syncState(state);
    layoutTopBar(ui, logicalW);
    if (menuPath_.empty()) return;

    for (int i = 0; i < int(topRects_.size()); ++i) {
        if (pointInRect(mouseX, mouseY, topRects_[i])) {
            if (menuPath_[0] != i) menuPath_ = {i};
            return;
        }
    }

    const MenuLayout layout = buildLayout(ui, logicalW, logicalH, state);
    const int topDepth = topmostPanelAt(layout, mouseX, mouseY);
    if (topDepth < 0) return;

    for (const MenuHit& hit : layout.hits) {
        if (hit.depth != topDepth) continue;
        if (!pointInRect(mouseX, mouseY, hit.rect)) continue;
        if (hit.entry->label == "-") return;
        if (hit.entry->enabled && !hit.entry->children.empty()) {
            menuPath_ = hit.path;
        } else {
            menuPath_.resize(size_t(hit.depth + 1));
        }
        return;
    }
}

bool MenuBar::handleClick(UiDraw& ui, int logicalW, int logicalH,
                          float mouseX, float mouseY,
                          const MenuCheckState& state,
                          int& outActivatedId) {
    outActivatedId = 0;
    syncState(state);
    layoutTopBar(ui, logicalW);
    const bool wasOpen = !menuPath_.empty();

    for (int i = 0; i < int(topRects_.size()); ++i) {
        if (pointInRect(mouseX, mouseY, topRects_[i])) {
            if (!menuPath_.empty() && menuPath_[0] == i) {
                close();
            } else {
                menuPath_ = {i};
            }
            return true;
        }
    }

    if (mouseX >= 0.0f && mouseX < float(logicalW) &&
        mouseY >= 0.0f && mouseY < float(MENU_BAR_H)) {
        if (wasOpen) close();
        return true;
    }

    if (menuPath_.empty()) return false;

    const MenuLayout layout = buildLayout(ui, logicalW, logicalH, state);
    const int topDepth = topmostPanelAt(layout, mouseX, mouseY);
    if (topDepth >= 0) {
        for (const MenuHit& hit : layout.hits) {
            if (hit.depth != topDepth) continue;
            if (!pointInRect(mouseX, mouseY, hit.rect)) continue;
            if (hit.entry->label == "-" || !hit.entry->enabled) {
                return true;
            }
            if (!hit.entry->children.empty()) {
                menuPath_ = hit.path;
                return true;
            }
            outActivatedId = hit.entry->id;
            close();
            return true;
        }
        return true;
    }

    close();
    return wasOpen;
}

void MenuBar::close() {
    menuPath_.clear();
}

bool MenuBar::handleKey(UiDraw& ui, int logicalW, int logicalH,
                        SDL_Keycode key, const MenuCheckState& state,
                        int& outActivatedId) {
    (void)ui;
    (void)logicalW;
    (void)logicalH;
    outActivatedId = 0;
    if (menuPath_.empty() || model_.empty()) return false;
    syncState(state);

    if (key == SDLK_ESCAPE) {
        close();
        return true;
    }

    const int topCount = int(model_.size());
    int top = std::clamp(menuPath_[0], 0, topCount - 1);
    menuPath_[0] = top;

    // Resolve the entry vector owning the currently highlighted item (depth >= 1),
    // or the top-level dropdown if only top is open.
    const std::vector<MenuEntry>* curList = &model_[size_t(top)].children;
    for (size_t d = 1; d + 1 < menuPath_.size(); ++d) {
        const int idx = menuPath_[d];
        if (idx < 0 || idx >= int(curList->size()) ||
            (*curList)[size_t(idx)].children.empty() ||
            !(*curList)[size_t(idx)].enabled) {
            menuPath_.resize(d + 1);
            break;
        }
        curList = &(*curList)[size_t(idx)].children;
    }

    if (key == SDLK_DOWN || key == SDLK_UP) {
        const int delta = (key == SDLK_DOWN) ? 1 : -1;
        if (menuPath_.size() == 1) {
            const int first = nextSelectableEntry(*curList, -1, delta);
            if (first >= 0) menuPath_.push_back(first);
        } else {
            const int next = nextSelectableEntry(*curList, menuPath_.back(), delta);
            if (next >= 0) menuPath_.back() = next;
        }
        return true;
    }

    if (key == SDLK_RIGHT) {
        if (menuPath_.size() >= 2) {
            const int sel = menuPath_.back();
            if (sel >= 0 && sel < int(curList->size())) {
                const MenuEntry& e = (*curList)[size_t(sel)];
                if (e.enabled && !e.children.empty()) {
                    const int first = nextSelectableEntry(e.children, -1, 1);
                    if (first >= 0) {
                        menuPath_.push_back(first);
                        return true;
                    }
                }
            }
        }
        top = (top + 1) % topCount;
        menuPath_ = {top};
        const int first = nextSelectableEntry(model_[size_t(top)].children, -1, 1);
        if (first >= 0) menuPath_.push_back(first);
        return true;
    }

    if (key == SDLK_LEFT) {
        if (menuPath_.size() > 2) {
            menuPath_.pop_back();
        } else {
            top = (top + topCount - 1) % topCount;
            menuPath_ = {top};
            const int first = nextSelectableEntry(model_[size_t(top)].children, -1, 1);
            if (first >= 0) menuPath_.push_back(first);
        }
        return true;
    }

    if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
        if (menuPath_.size() == 1) {
            const int first = nextSelectableEntry(*curList, -1, 1);
            if (first >= 0) menuPath_.push_back(first);
            return true;
        }
        const int sel = menuPath_.back();
        if (sel >= 0 && sel < int(curList->size())) {
            const MenuEntry& e = (*curList)[size_t(sel)];
            if (!e.enabled || e.label == "-") return true;
            if (!e.children.empty()) {
                const int first = nextSelectableEntry(e.children, -1, 1);
                if (first >= 0) menuPath_.push_back(first);
                return true;
            }
            outActivatedId = e.id;
            close();
            return true;
        }
        return true;
    }

    // Consume all other keys while a menu is open so hidden dialogs don't react.
    return true;
}
