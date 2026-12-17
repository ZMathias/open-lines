#pragma once

#include <SDL3/SDL.h>

#include "ui_draw.h"
#include "ui_types.h"

#include <string>
#include <vector>

struct MenuEntry {
    std::string label;
    int id = 0;
    std::vector<MenuEntry> children;
    bool enabled = true;

    MenuEntry() = default;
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

enum class MenuCheckKind {
    None,
    Check,
    RadioExact,
    RadioApprox
};

struct MenuCheckState {
    int selectedModeHandle = 2;
    int activeSizeSet = 1;
    int preferredSet = 0; // 0 = auto, 1/2/3 = fixed
    std::vector<std::string> assetPackLabels;
    int selectedAssetPack = -1;
    bool autosave = true;
    bool showHints = true;
    bool fullscreen = false;
    bool pathPreview = true;
    bool colorblind = false;
    bool reducedMotion = false;
    bool proceduralGraphics = false;
    bool sfxOn = true;
    bool musicOn = true;
    float sfxVolume = 0.70f;
    float musicVolume = 0.40f;
    bool canUndo = false;
    bool personalLetterUnlocked = false;
};

// Modern dark-slate glass top menu ribbon and cascading dropdown menu controller.
class MenuBar {
public:
    MenuBar();

    void draw(UiDraw& ui, int logicalW, int logicalH,
              float mouseX, float mouseY,
              const MenuCheckState& state,
              const std::string& rightStatus = "");

    void handleMotion(UiDraw& ui, int logicalW, int logicalH,
                      float mouseX, float mouseY,
                      const MenuCheckState& state);

    bool handleClick(UiDraw& ui, int logicalW, int logicalH,
                     float mouseX, float mouseY,
                     const MenuCheckState& state,
                     int& outActivatedId);

    bool handleKey(UiDraw& ui, int logicalW, int logicalH,
                   SDL_Keycode key, const MenuCheckState& state,
                   int& outActivatedId);

    void close();

    bool isOpen() const { return !menuPath_.empty(); }
    const std::vector<int>& menuPath() const { return menuPath_; }
    void setMenuPath(const std::vector<int>& path) { menuPath_ = path; }
    int height() const { return MENU_BAR_H; }

    const std::vector<MenuEntry>& entries() const { return model_; }
    void prepareEntries(const MenuCheckState& state);
    static MenuCheckKind entryCheckKind(const MenuEntry& entry, const MenuCheckState& state);
    static std::string entryTag(const MenuEntry& entry, const MenuCheckState& state);
    static std::string displayLabel(const std::string& label);
    static std::string shortcutLabel(const std::string& label);
    static char mnemonicChar(const std::string& label);

private:
    void syncState(const MenuCheckState& state);
    void layoutTopBar(UiDraw& ui, int logicalW);
    MenuLayout buildLayout(UiDraw& ui, int logicalW, int logicalH,
                           const MenuCheckState& state);

    std::vector<MenuEntry> model_;
    std::vector<SDL_FRect> topRects_;
    std::vector<int> menuPath_;
};
