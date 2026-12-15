#pragma once

#include "game.h"
#include "ui_types.h"

#include <cstdint>
#include <deque>
#include <optional>

/// Static title, body copy, and illustration key for an interactive hint dialog.
struct HintContent {
    HintId id = HintId::Combo;
    const char* title = "";
    const char* body = "";
    const char* imageKey = "";
};

/// Manages interactive gameplay hint offers, cloud bubble timing, and persistence masks.
class HintManager {
public:
    /// Loads enabled flag and per-hint suppression bitmask from settings.
    void syncFromSettings(const UserSettings& s);

    /// Writes enabled flag and per-hint suppression bitmask back into settings.
    void writeToSettings(UserSettings& s) const;

    /// Enables or disables automatic hint offers (disabling clears pending offers).
    void setEnabled(bool enabled);

    /// Returns true if automatic hint offers are enabled.
    bool enabled() const { return enabled_; }

    /// Returns the persistent bitmask of hints that have already been viewed.
    uint32_t shownMask() const { return shownMask_; }

    /// Replaces the persistent viewed-hints bitmask and prunes viewed queued offers.
    void setShownMask(uint32_t mask);

    /// Resets per-session hint tracking (click counter, session seen mask, pending/open state).
    void resetForNewSession();

    /// Records a two-click move; offers HintId::DragMove once 15 consecutive click moves occur.
    void recordClickMove();

    /// Records a drag-and-drop move, resetting the consecutive click-only move counter.
    void recordDragMove();

    /// Returns the current number of consecutive click-only moves.
    int clickOnlyMoves() const { return clickOnlyMoves_; }

    /// Offers a hint cloud if enabled and not suppressed/seen; queues if another hint is pending.
    bool offer(HintId id);

    /// Offers the hint corresponding to a special PieceKind, if any.
    bool offerForPiece(PieceKind kind);

    /// Advances the floating hint cloud pop-in (~0.456s) and idle bobbing timer.
    void update(float dt);

    /// Returns true if a hint cloud offer is currently visible on the board.
    bool hasPendingOffer() const { return pendingHint_.has_value(); }

    /// Returns the currently offered hint id, if any.
    std::optional<HintId> pendingHint() const { return pendingHint_; }

    /// Returns normalized cloud pop-in progress in [0, 1].
    float cloudPopProgress() const { return cloudPopT_; }

    /// Returns accumulated idle elapsed seconds for the current cloud offer.
    float cloudIdleTime() const { return cloudIdleT_; }

    /// Moves the currently offered pending hint into the open modal state.
    bool openOfferedHint();

    /// Opens a specific hint modal directly (e.g. --screen hint), bypassing enabled/mask checks.
    void openExplicit(HintId id);

    /// Returns the currently open hint modal id, if any.
    std::optional<HintId> openHint() const { return openHint_; }

    /// Returns the checkbox state for "Don't show this window again".
    bool dontShowAgain() const { return dontShowAgain_; }

    /// Sets the checkbox state for "Don't show this window again".
    void setDontShowAgain(bool v) { dontShowAgain_ = v; }

    /// Closes the open hint modal, optionally suppressing it permanently, and promotes deferred hints.
    void closeOpenHint(bool applyDontShowAgain);

    /// Returns the static English copy and asset key for the given HintId.
    static const HintContent& content(HintId id);

private:
    static uint32_t hintBit(HintId id);
    static bool isValidHint(HintId id);
    bool isSuppressedOrSeen(HintId id) const;
    void promoteDeferred();

    bool enabled_ = true;
    uint32_t shownMask_ = 0;
    uint32_t sessionSeenMask_ = 0;
    int clickOnlyMoves_ = 0;

    std::optional<HintId> pendingHint_;
    std::optional<HintId> openHint_;
    std::deque<HintId> deferred_;

    float cloudPopT_ = 0.0f;
    float cloudIdleT_ = 0.0f;
    bool dontShowAgain_ = false;
};
