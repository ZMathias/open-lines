#pragma once

#include <SDL3/SDL.h>

#include "assets.h"
#include "game.h"
#include "level.h"
#include "ui_draw.h"
#include "ui_types.h"
#include "view_metrics.h"

#include <map>
#include <string>
#include <vector>

/// Actions emitted by modal dialogs back to the application controller.
enum class DialogActionType {
    None,
    CloseToGame,
    NewGame,
    OpenScreen,
    SwitchHighscoreMode,
    ToggleHighscoresMonth,
    ResetHighscoresRequest,
    ResetStatsRequest,
    ConfirmAccepted,
    ConfirmCancelled,
    ApplyCustomMode,
    HintDismissed,
    SubmitHighscoreName,
    SkipHighscoreName
};

/// Result payload returned from dialog click or keyboard interactions.
struct DialogAction {
    DialogActionType type = DialogActionType::None;
    Screen targetScreen = Screen::Game;
    int intParam = 0;
    bool boolParam = false;
    std::string textParam;
    CustomLevelConfig customConfig{};
    ConfirmKind confirmKind = ConfirmKind::None;
};

/// Read-only snapshot of game, persistence, and hint state rendered by dialogs.
struct DialogViewData {
    const Game* game = nullptr;
    const std::vector<LevelData>* levels = nullptr;
    const AllTimeStats* allTime = nullptr;
    const std::map<int, std::vector<HighscoreEntry>>* highscores = nullptr;
    int selectedLevel = 2;
    int highscoreMode = 2;
    bool highscoreThisMonth = false;
    std::string highscoreNotice;
    int pendingScore = 0;
    int pendingMode = 2;
    int pendingRank = -1;
    std::string hintTitle;
    std::string hintBody;
    std::string hintImageKey;
    float animTime = 0.0f;
};

/// Manages state, responsive layout, rendering, and input for all modal screens.
class Dialogs {
public:
    /// Returns the active Statistics tab index (0=Overview, 1=Row Lengths, 2=Combos).
    int statsTab() const { return statsTab_; }
    /// Sets the active Statistics tab index, clamped to 0..2.
    void setStatsTab(int tab);

    /// Returns true when Statistics displays all-time aggregates rather than current game.
    bool statsAllTime() const { return statsAllTime_; }
    /// Switches Statistics between current game and all-time aggregates.
    void setStatsAllTime(bool v) { statsAllTime_ = v; }

    /// Returns the active Tutorial page index (0..4).
    int tutorialPage() const { return tutorialPage_; }
    /// Sets the active Tutorial page index, clamped to 0..4.
    void setTutorialPage(int p);

    /// Returns the state of the "Don't show this window again" hint checkbox.
    bool hintDontShowAgain() const { return hintDontShowAgain_; }
    /// Sets the state of the "Don't show this window again" hint checkbox.
    void setHintDontShowAgain(bool v) { hintDontShowAgain_ = v; }

    /// Returns the editable custom level settings draft.
    const CustomLevelConfig& customDraft() const { return customDraft_; }
    /// Initializes the custom mode editor draft from an existing configuration.
    void beginCustomMode(const CustomLevelConfig& cfg);

    /// Returns the active confirmation dialog kind.
    ConfirmKind confirmKind() const { return confirmKind_; }
    /// Returns the active confirmation dialog title.
    const std::string& confirmTitle() const { return confirmTitle_; }
    /// Returns the active confirmation dialog body message.
    const std::string& confirmMessage() const { return confirmMessage_; }
    /// Configures the confirmation dialog title, message, and semantic kind.
    void openConfirm(ConfirmKind kind, const std::string& title, const std::string& message);

    /// Returns the player name buffer edited in the highscore NameEntry modal.
    const std::string& nameInput() const { return nameInput_; }
    /// Initializes the NameEntry input buffer with a starting player name.
    void beginNameEntry(const std::string& initialName);

    /// Updates layout metrics (dp, safe insets, narrow/touch mode) before draw/input.
    void setMetrics(const ViewMetrics& metrics);
    void resetScroll();

    /// Touch scroll/tap wrapper around handleClick for scrollable narrow dialogs.
    bool handleTouchDown(Screen screen, int viewW, int viewH, float mx, float my);
    bool handleTouchMotion(Screen screen, int viewW, int viewH, float mx, float my);
    bool handleTouchUp(Screen screen, int viewW, int viewH, float mx, float my,
                       const DialogViewData& data, DialogAction& outAction);

    /// Returns the NameEntry text input box in logical viewport coordinates.
    SDL_FRect nameInputRect(int viewW, int viewH) const;

    /// Renders the modal dialog for the given screen into the logical viewport.
    void draw(UiDraw& ui, const Assets& assets, Screen screen,
              int viewW, int viewH, float mouseX, float mouseY,
              const DialogViewData& data);

    /// Handles a mouse click in logical viewport coordinates for the active dialog.
    DialogAction handleClick(Screen screen, int viewW, int viewH,
                             float mx, float my, const DialogViewData& data);

    /// Handles keyboard navigation, shortcuts, and editing for the active dialog.
    DialogAction handleKey(Screen screen, SDL_Keycode key, SDL_Keymod mod,
                           const DialogViewData& data);

    /// Appends typed UTF-8 characters when the NameEntry screen is active.
    void handleTextInput(Screen screen, const char* text);

private:
    int statsTab_ = 0;
    bool statsAllTime_ = false;
    int tutorialPage_ = 0;
    bool hintDontShowAgain_ = false;
    CustomLevelConfig customDraft_{};
    ConfirmKind confirmKind_ = ConfirmKind::None;
    std::string confirmTitle_;
    std::string confirmMessage_;
    std::string nameInput_;

    ViewMetrics metrics_{};
    float scrollY_ = 0.0f;
    bool touchDragging_ = false;
    float touchLastY_ = 0.0f;
    float touchMoved_ = 0.0f;
};
