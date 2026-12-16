#include "touch_menu.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kHeaderH = 54.0f;
constexpr float kRowH = 52.0f;
constexpr float kSepH = 10.0f;
constexpr float kPad = 12.0f;

bool isHiddenOnMobile(const MenuEntry& e, const MenuCheckState& state) {
    if (e.id == MenuFullscreen || e.id == MenuQuit ||
        e.id == MenuSizeAuto || e.id == MenuSize1 ||
        e.id == MenuSize2 || e.id == MenuSize3) {
        return true;
    }
    if (e.label == "Graphics Size") return true;
    if (e.label == "Asset Pack" && state.assetPackLabels.size() <= 1) return true;
    return false;
}

} // namespace

void TouchMenu::open() {
    open_ = true;
    navPath_.clear();
    scrollY_ = 0.0f;
    dragging_ = false;
    pressedRow_ = -1;
}

void TouchMenu::close() {
    open_ = false;
    navPath_.clear();
    scrollY_ = 0.0f;
    dragging_ = false;
    pressedRow_ = -1;
}

TouchMenu::SheetLayout TouchMenu::buildLayout(const ViewMetrics& vm,
                                              const MenuCheckState& state,
                                              const std::vector<MenuEntry>& roots) const {
    SheetLayout out;
    const float safeX = vm.insets.left + 8.0f;
    const float safeY = vm.insets.top + 8.0f;
    const float safeW = std::max(260.0f, float(vm.logicalW) - vm.insets.left - vm.insets.right - 16.0f);
    const float safeH = std::max(220.0f, float(vm.logicalH) - vm.insets.top - vm.insets.bottom - 16.0f);

    const std::vector<MenuEntry>* list = &roots;
    out.title = "Menu";
    for (int idx : navPath_) {
        if (idx < 0 || idx >= int(list->size())) break;
        const MenuEntry& parent = (*list)[size_t(idx)];
        out.title = MenuBar::displayLabel(parent.label);
        list = &parent.children;
    }

    // Filter desktop-only entries and normalize separators.
    bool prevSep = true;
    for (int i = 0; i < int(list->size()); ++i) {
        const MenuEntry& e = (*list)[size_t(i)];
        if (isHiddenOnMobile(e, state)) continue;
        if (e.label == "-") {
            if (!prevSep) {
                out.rows.push_back(FlatRow{&e, i, true, kSepH});
                out.totalContentH += kSepH;
                prevSep = true;
            }
            continue;
        }
        prevSep = false;
        out.rows.push_back(FlatRow{&e, i, false, kRowH});
        out.totalContentH += kRowH;
    }
    while (!out.rows.empty() && out.rows.back().isSeparator) {
        out.totalContentH -= out.rows.back().height;
        out.rows.pop_back();
    }

    const bool bottomSheet = vm.portrait || vm.logicalW < 640;
    const float desiredH = kHeaderH + out.totalContentH + kPad * 2.0f;
    if (bottomSheet) {
        const float w = std::min(560.0f, safeW);
        const float h = std::min(safeH * 0.85f, std::max(200.0f, desiredH));
        const float x = safeX + (safeW - w) * 0.5f;
        const float y = safeY + safeH - h;
        out.panel = SDL_FRect{x, y, w, h};
    } else {
        const float w = std::min(400.0f, std::max(280.0f, safeW * 0.55f));
        const float h = std::min(safeH, std::max(240.0f, desiredH));
        const float x = safeX + safeW - w;
        const float y = safeY + (safeH - h) * 0.5f;
        out.panel = SDL_FRect{x, y, w, h};
    }

    out.header = SDL_FRect{out.panel.x, out.panel.y, out.panel.w, kHeaderH};
    if (!navPath_.empty()) {
        out.backBtn = SDL_FRect{out.panel.x + 8.0f, out.panel.y + 3.0f, 84.0f, 48.0f};
    }
    out.closeBtn = SDL_FRect{out.panel.x + out.panel.w - 86.0f, out.panel.y + 3.0f, 78.0f, 48.0f};
    out.body = SDL_FRect{out.panel.x + kPad, out.panel.y + kHeaderH + 6.0f,
                         std::max(100.0f, out.panel.w - kPad * 2.0f),
                         std::max(40.0f, out.panel.h - kHeaderH - 14.0f)};
    out.maxScroll = std::max(0.0f, out.totalContentH - out.body.h);
    return out;
}

void TouchMenu::draw(UiDraw& ui, const ViewMetrics& vm, const MenuCheckState& state,
                     const std::vector<MenuEntry>& roots, const std::string& status) {
    if (!open_) return;
    SDL_Renderer* renderer = ui.renderer();
    if (!renderer) return;

    const SheetLayout l = buildLayout(vm, state, roots);
    const float curScroll = std::clamp(scrollY_, 0.0f, l.maxScroll);

    ui.drawBackdropDim(float(vm.logicalW), float(vm.logicalH), 165);
    ui.drawCardPanel(l.panel.x, l.panel.y, l.panel.w, l.panel.h);

    const float bt = ui.borderThickness(1.0f);
    ui.drawGradientRect(l.header.x + bt * 2.0f, l.header.y + bt * 2.0f,
                        std::max(1.0f, l.header.w - bt * 4.0f), l.header.h - bt * 2.0f,
                        SDL_Color{28, 48, 80, 200}, SDL_Color{16, 26, 44, 60});
    ui.drawHLine(l.panel.x + kPad, l.panel.x + l.panel.w - kPad,
                 l.header.y + l.header.h, SDL_Color{78, 122, 182, 160}, 1.0f);

    if (!navPath_.empty()) {
        ui.drawModernButton(l.backBtn, "< Back", 13, false);
        ui.drawTextShadow(l.title, l.panel.x + l.panel.w * 0.5f,
                          l.header.y + (l.header.h - ui.lineHeight(16, true)) * 0.5f,
                          16, SDL_Color{240, 248, 255, 255}, 1);
    } else {
        const float tx = l.panel.x + kPad + 4.0f;
        const float ty = l.header.y + (status.empty() ? (l.header.h - ui.lineHeight(16, true)) * 0.5f : 8.0f);
        ui.drawTextShadow(l.title, tx, ty, 16, SDL_Color{240, 248, 255, 255}, 0);
        if (!status.empty()) {
            ui.drawText(status, tx, ty + ui.lineHeight(16, true) + 1.0f, 11,
                        SDL_Color{154, 184, 222, 230}, 0);
        }
    }
    ui.drawModernButton(l.closeBtn, "Close", 13, false);

    // Clip scrolling list body in logical renderer coordinates (active render scale applies).
    const SDL_Rect clip{
        int(std::floor(l.body.x)),
        int(std::floor(l.body.y)),
        std::max(1, int(std::ceil(l.body.w))),
        std::max(1, int(std::ceil(l.body.h)))
    };
    SDL_SetRenderClipRect(renderer, &clip);

    float y = l.body.y - curScroll;
    for (int i = 0; i < int(l.rows.size()); ++i) {
        const FlatRow& fr = l.rows[size_t(i)];
        const float rowTop = y;
        const float rowBot = y + fr.height;
        y = rowBot;
        if (rowBot < l.body.y || rowTop > l.body.y + l.body.h) continue;

        if (fr.isSeparator) {
            const float sy = rowTop + fr.height * 0.5f;
            ui.drawHLine(l.body.x + 8.0f, l.body.x + l.body.w - 8.0f, sy,
                         SDL_Color{76, 112, 164, 110}, 1.0f);
            continue;
        }

        const MenuEntry& e = *fr.entry;
        const SDL_FRect r{l.body.x, rowTop + 2.0f, l.body.w, fr.height - 4.0f};
        const bool pressed = (i == pressedRow_) && e.enabled;

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        if (pressed) {
            ui.drawGradientRect(r.x, r.y, r.w, r.h,
                                SDL_Color{48, 96, 164, 240}, SDL_Color{32, 68, 124, 240});
        } else {
            ui.drawGradientRect(r.x, r.y, r.w, r.h,
                                SDL_Color{22, 34, 56, 210}, SDL_Color{16, 25, 42, 210});
        }
        ui.strokeRect(r, pressed ? SDL_Color{124, 194, 255, 245} : SDL_Color{56, 86, 130, 140}, 1.0f);

        const float iconCx = r.x + 18.0f;
        const float cy = r.y + r.h * 0.5f;
        const MenuCheckKind chk = MenuBar::entryCheckKind(e, state);
        if (chk == MenuCheckKind::Check) {
            ui.drawCheckmark(iconCx, cy, 13.0f,
                             e.enabled ? SDL_Color{132, 212, 255, 255} : SDL_Color{96, 108, 126, 200});
        } else if (chk == MenuCheckKind::RadioExact || chk == MenuCheckKind::RadioApprox) {
            ui.drawRadioMark(iconCx, cy, 5.5f, chk == MenuCheckKind::RadioExact,
                             e.enabled ? SDL_Color{110, 186, 250, 230} : SDL_Color{96, 108, 126, 180},
                             e.enabled ? SDL_Color{132, 212, 255, 255} : SDL_Color{96, 108, 126, 180},
                             SDL_Color{96, 172, 245, 55});
        }

        const SDL_Color lblColor = e.enabled ? SDL_Color{232, 242, 255, 255}
                                             : SDL_Color{110, 122, 142, 220};
        const int lblSz = 14;
        ui.drawText(MenuBar::displayLabel(e.label), r.x + 34.0f,
                    r.y + (r.h - ui.lineHeight(lblSz)) * 0.5f, lblSz, lblColor);

        const std::string tag = MenuBar::entryTag(e, state);
        float rightEdge = r.x + r.w - 14.0f;
        if (!e.children.empty()) {
            ui.drawChevron(rightEdge - 4.0f, cy, 8.0f, SDL_Color{164, 200, 242, 235});
            rightEdge -= 16.0f;
        }
        if (!tag.empty() && e.id == 0) {
            // Show value tags for submenus (e.g. "2x", "75%"); omit desktop keyboard shortcuts.
            ui.drawText(tag, rightEdge, r.y + (r.h - ui.lineHeight(12)) * 0.5f, 12,
                        SDL_Color{150, 186, 226, 230}, 2);
        }
    }

    SDL_SetRenderClipRect(renderer, nullptr);
}

bool TouchMenu::handleDown(const ViewMetrics& vm, float x, float y,
                           const MenuCheckState& state, const std::vector<MenuEntry>& roots) {
    if (!open_) return false;
    const SheetLayout l = buildLayout(vm, state, roots);
    scrollY_ = std::clamp(scrollY_, 0.0f, l.maxScroll);

    if (!pointInRect(x, y, l.panel)) {
        dragging_ = false;
        pressedRow_ = -1;
        close();
        return true;
    }

    dragging_ = true;
    dragStartY_ = y;
    dragLastY_ = y;
    dragMoved_ = 0.0f;
    pressedRow_ = -1;

    if (pointInRect(x, y, l.body)) {
        float rowY = l.body.y - scrollY_;
        for (int i = 0; i < int(l.rows.size()); ++i) {
            const FlatRow& fr = l.rows[size_t(i)];
            const SDL_FRect r{l.body.x, rowY + 2.0f, l.body.w, fr.height - 4.0f};
            if (!fr.isSeparator && pointInRect(x, y, r)) {
                pressedRow_ = i;
                break;
            }
            rowY += fr.height;
        }
    }
    return true;
}

bool TouchMenu::handleMotion(const ViewMetrics& vm, float x, float y,
                             const MenuCheckState& state, const std::vector<MenuEntry>& roots) {
    if (!open_ || !dragging_) return false;
    (void)x;
    const float dy = y - dragLastY_;
    dragLastY_ = y;
    dragMoved_ += std::abs(dy);
    if (dragMoved_ > 8.0f) {
        pressedRow_ = -1;
        const SheetLayout l = buildLayout(vm, state, roots);
        scrollY_ = std::clamp(scrollY_ - dy, 0.0f, l.maxScroll);
    }
    return true;
}

bool TouchMenu::handleUp(const ViewMetrics& vm, float x, float y,
                         const MenuCheckState& state, const std::vector<MenuEntry>& roots,
                         int& outActivatedId) {
    outActivatedId = 0;
    if (!open_) return false;
    const SheetLayout l = buildLayout(vm, state, roots);
    scrollY_ = std::clamp(scrollY_, 0.0f, l.maxScroll);

    const bool wasDrag = dragMoved_ > 10.0f;
    dragging_ = false;
    pressedRow_ = -1;
    if (wasDrag) return true;

    if (!navPath_.empty() && pointInRect(x, y, l.backBtn)) {
        navPath_.pop_back();
        scrollY_ = 0.0f;
        return true;
    }
    if (pointInRect(x, y, l.closeBtn)) {
        close();
        return true;
    }
    if (!pointInRect(x, y, l.body)) {
        return true;
    }

    float rowY = l.body.y - scrollY_;
    for (int i = 0; i < int(l.rows.size()); ++i) {
        const FlatRow& fr = l.rows[size_t(i)];
        const SDL_FRect r{l.body.x, rowY + 2.0f, l.body.w, fr.height - 4.0f};
        if (!fr.isSeparator && pointInRect(x, y, r) && fr.entry) {
            const MenuEntry& e = *fr.entry;
            if (!e.children.empty()) {
                navPath_.push_back(fr.indexInParent);
                scrollY_ = 0.0f;
            } else if (e.enabled && e.id != 0) {
                outActivatedId = e.id;
                close();
            }
            return true;
        }
        rowY += fr.height;
    }
    return true;
}
