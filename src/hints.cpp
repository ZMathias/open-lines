#include "hints.h"

#include <algorithm>
#include <array>

namespace {

constexpr float kCloudPopDuration = 0.456f;
constexpr int kDragHintThreshold = 15;

// Clear, player-friendly hints for combos, controls, and special pieces.
constexpr std::array<HintContent, static_cast<size_t>(HintId::Count)> kHintTable = {{
    {
        HintId::Combo,
        "Combo Bonus!",
        "You cleared lines on two moves in a row, so your points were doubled (2x).\n\n"
        "Clear another line on your very next move to hit 3x! The bonus keeps "
        "growing as long as every move clears a line.",
        "combo"
    },
    {
        HintId::DragMove,
        "Tip: Drag to Move",
        "You can move balls in two ways: click a ball and then click an empty square, "
        "or simply click and drag it right where you want it to go.\n\n"
        "Give dragging a try if you want faster moves.",
        "questionsign"
    },
    {
        HintId::InvalidMove,
        "Blocked Path",
        "That ball cannot reach that square. Balls can only roll up, down, left, "
        "or right through empty squares, never diagonally or through other balls.\n\n"
        "Look for an open lane around the other pieces.",
        "nopath"
    },
    {
        HintId::TwoColor,
        "Two-Color Ball",
        "A Two-Color ball counts as either of its two colors. For example, a green "
        "and yellow ball works in a green line or a yellow line.\n\n"
        "It scores the exact same points as a normal ball.",
        "twocolor"
    },
    {
        HintId::Joker,
        "Joker Ball",
        "The Joker is a wildcard that fits into any color line.\n\n"
        "Note: A line must have at least one normal or Two-Color ball. A line made "
        "only of wildcards will not clear.",
        "joker"
    },
    {
        HintId::PaintBucket,
        "Paint Bucket",
        "Clearing a Paint Bucket in a line splashes all nearby balls in a 5x5 square "
        "with one random color.\n\n"
        "This often finishes new lines right away and starts big combo chains.",
        "bucket"
    },
    {
        HintId::Dynamite,
        "Dynamite Stick",
        "Dynamite works as any color like a Joker. When cleared, it blows up every "
        "other ball on the board that matches the line's main color!\n\n"
        "You only score for the cleared line itself, but Dynamite is a huge help "
        "when the board gets crowded.",
        "dynamite"
    },
    {
        HintId::Multiplier,
        "Score Multipliers",
        "Clearing a line with a Multiplier boosts that line's points by 3x, 6x, or 9x. "
        "For example, a 5-ball line (3 pts) with a 6x piece scores 18 points!\n\n"
        "Two Multipliers in the same line do not stack: only the biggest one counts.",
        "multi"
    },
    {
        HintId::Propeller,
        "Fan",
        "The Fan cannot be moved by hand, though you can still clear it with any color "
        "like a Joker.\n\n"
        "At the end of a turn, a Fan blows the nearest ball in a straight open line "
        "(up, down, left, or right) as far as it can go, then vanishes. Clear Fans "
        "early so they do not scatter your setup.",
        "fan"
    },
    {
        HintId::Hourglass,
        "Hourglass",
        "The Hourglass only appears in Time Based mode. It works just like a Joker "
        "and adds +15 extra seconds to your timer when cleared.",
        "hourglass"
    },
    {
        HintId::Magnet,
        "Magnet",
        "The Magnet moves freely anywhere on an open path and works like a Joker "
        "to match any color line.\n\n"
        "At the end of a turn, a Magnet pulls the nearest ball along an open "
        "straight lane (up, down, left, or right) right up next to itself.",
        "magnet"
    },
}};

} // namespace

bool HintManager::isValidHint(HintId id) {
    const int idx = static_cast<int>(id);
    return idx >= 0 && idx < static_cast<int>(HintId::Count);
}

uint32_t HintManager::hintBit(HintId id) {
    if (!isValidHint(id)) return 0u;
    return uint32_t{1} << static_cast<int>(id);
}

bool HintManager::isSuppressedOrSeen(HintId id) const {
    const uint32_t bit = hintBit(id);
    return bit == 0u || ((shownMask_ & bit) != 0u) || ((sessionSeenMask_ & bit) != 0u);
}

void HintManager::syncFromSettings(const UserSettings& s) {
    setEnabled(s.showHints);
    setShownMask(s.shownHintsMask);
}

void HintManager::writeToSettings(UserSettings& s) const {
    s.showHints = enabled_;
    s.shownHintsMask = shownMask_;
}

void HintManager::setEnabled(bool enabled) {
    enabled_ = enabled;
    if (!enabled_) {
        pendingHint_.reset();
        deferred_.clear();
        cloudPopT_ = 0.0f;
        cloudIdleT_ = 0.0f;
    }
}

void HintManager::setShownMask(uint32_t mask) {
    shownMask_ = mask;
    deferred_.erase(
        std::remove_if(deferred_.begin(), deferred_.end(),
                       [this](HintId id) { return (shownMask_ & hintBit(id)) != 0u; }),
        deferred_.end());
    if (pendingHint_.has_value() && ((shownMask_ & hintBit(*pendingHint_)) != 0u)) {
        pendingHint_.reset();
        cloudPopT_ = 0.0f;
        cloudIdleT_ = 0.0f;
        promoteDeferred();
    }
}

void HintManager::resetForNewSession() {
    clickOnlyMoves_ = 0;
    sessionSeenMask_ = 0;
    pendingHint_.reset();
    openHint_.reset();
    deferred_.clear();
    cloudPopT_ = 0.0f;
    cloudIdleT_ = 0.0f;
    dontShowAgain_ = false;
}

void HintManager::recordClickMove() {
    ++clickOnlyMoves_;
    if (clickOnlyMoves_ >= kDragHintThreshold) {
        offer(HintId::DragMove);
    }
}

void HintManager::recordDragMove() {
    clickOnlyMoves_ = 0;
}

bool HintManager::offer(HintId id) {
    if (!isValidHint(id) || !enabled_ || isSuppressedOrSeen(id)) {
        return false;
    }
    if (openHint_.has_value() && *openHint_ == id) {
        return false;
    }
    if (!pendingHint_.has_value()) {
        pendingHint_ = id;
        cloudPopT_ = 0.0f;
        cloudIdleT_ = 0.0f;
        return true;
    }
    if (*pendingHint_ == id) {
        return false;
    }
    if (std::find(deferred_.begin(), deferred_.end(), id) != deferred_.end()) {
        return false;
    }
    if (deferred_.size() < static_cast<size_t>(HintId::Count)) {
        deferred_.push_back(id);
    }
    return true;
}

bool HintManager::offerForPiece(PieceKind kind) {
    switch (kind) {
    case PieceKind::TwoColor: return offer(HintId::TwoColor);
    case PieceKind::Joker: return offer(HintId::Joker);
    case PieceKind::PaintBucket: return offer(HintId::PaintBucket);
    case PieceKind::Dynamite: return offer(HintId::Dynamite);
    case PieceKind::Multiplier: return offer(HintId::Multiplier);
    case PieceKind::Propeller: return offer(HintId::Propeller);
    case PieceKind::Hourglass: return offer(HintId::Hourglass);
    case PieceKind::Magnet: return offer(HintId::Magnet);
    case PieceKind::Empty:
    case PieceKind::Regular:
        return false;
    }
    return false;
}

void HintManager::update(float dt) {
    if (!pendingHint_.has_value() || dt <= 0.0f) return;
    cloudPopT_ = std::min(1.0f, cloudPopT_ + dt / kCloudPopDuration);
    cloudIdleT_ += dt;
}

bool HintManager::openOfferedHint() {
    if (!pendingHint_.has_value()) return false;
    const HintId id = *pendingHint_;
    pendingHint_.reset();
    const uint32_t bit = hintBit(id);
    sessionSeenMask_ |= bit;
    shownMask_ |= bit;
    openHint_ = id;
    dontShowAgain_ = false;
    cloudPopT_ = 0.0f;
    cloudIdleT_ = 0.0f;
    return true;
}

void HintManager::openExplicit(HintId id) {
    if (!isValidHint(id)) return;
    openHint_ = id;
    dontShowAgain_ = false;
}

void HintManager::closeOpenHint(bool /*applyDontShowAgain*/) {
    if (openHint_.has_value()) {
        const uint32_t bit = hintBit(*openHint_);
        sessionSeenMask_ |= bit;
        shownMask_ |= bit;
        openHint_.reset();
    }
    dontShowAgain_ = false;
    promoteDeferred();
}

void HintManager::promoteDeferred() {
    if (!enabled_ || pendingHint_.has_value()) return;
    while (!deferred_.empty()) {
        const HintId next = deferred_.front();
        deferred_.pop_front();
        if (!isSuppressedOrSeen(next)) {
            pendingHint_ = next;
            cloudPopT_ = 0.0f;
            cloudIdleT_ = 0.0f;
            return;
        }
    }
}

const HintContent& HintManager::content(HintId id) {
    if (!isValidHint(id)) return kHintTable[0];
    return kHintTable[static_cast<size_t>(id)];
}
