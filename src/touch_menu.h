#pragma once

#include "menu_ui.h"
#include "ui_draw.h"
#include "view_metrics.h"

#include <string>
#include <vector>

/// Touch-first bottom sheet (portrait) / side drawer (landscape/tablet)
/// backed by MenuBar's MenuEntry tree.
class TouchMenu {
public:
    void open();
    void close();
    bool isOpen() const { return open_; }

    void draw(UiDraw& ui, const ViewMetrics& vm, const MenuCheckState& state,
              const std::vector<MenuEntry>& roots, const std::string& status);

    bool handleDown(const ViewMetrics& vm, float x, float y,
                    const MenuCheckState& state, const std::vector<MenuEntry>& roots);
    bool handleMotion(const ViewMetrics& vm, float x, float y,
                      const MenuCheckState& state, const std::vector<MenuEntry>& roots);
    bool handleUp(const ViewMetrics& vm, float x, float y,
                  const MenuCheckState& state, const std::vector<MenuEntry>& roots,
                  int& outActivatedId);

private:
    struct FlatRow {
        const MenuEntry* entry = nullptr;
        int indexInParent = -1;
        bool isSeparator = false;
        float height = 52.0f;
    };

    struct SheetLayout {
        SDL_FRect panel{};
        SDL_FRect header{};
        SDL_FRect backBtn{};
        SDL_FRect closeBtn{};
        SDL_FRect body{};
        std::string title;
        std::vector<FlatRow> rows;
        float totalContentH = 0.0f;
        float maxScroll = 0.0f;
    };

    SheetLayout buildLayout(const ViewMetrics& vm, const MenuCheckState& state,
                            const std::vector<MenuEntry>& roots) const;

    bool open_ = false;
    std::vector<int> navPath_;
    float scrollY_ = 0.0f;
    bool dragging_ = false;
    float dragStartY_ = 0.0f;
    float dragLastY_ = 0.0f;
    float dragMoved_ = 0.0f;
    int pressedRow_ = -1;
};
