#include "hints.h"

#include <algorithm>
#include <array>

namespace {

constexpr float kCloudPopDuration = 0.456f;
constexpr int kDragHintThreshold = 15;

// Strings transcribed from original languages.rc (#1027..#1046) with CRLF
// normalized and trial-only "full version" gating notices removed.
constexpr std::array<HintContent, static_cast<size_t>(HintId::Count)> kHintTable = {{
    {
        HintId::Combo,
        "Well done!",
        "You have just scored a combo by building 2 rows with 2 or fewer moves. "
        "This is why your score for the last move was doubled. Build another row "
        "with your next move to get the score for this row tripled!",
        "combo"
    },
    {
        HintId::DragMove,
        "Did you know?",
        "There are two ways to move game pieces: You can either click once on "
        "the piece itself and then again on the destination field (this is what "
        "you are currently doing). Or you can press the mouse button on the "
        "piece, keep it pressed and drag it to its destination.\n\n"
        "If you haven't done so already, you should give it a try. Many people "
        "find the second way to be much easier.",
        "questionsign"
    },
    {
        HintId::InvalidMove,
        "Invalid Move...",
        "The move you just attempted is not possible. Game pieces can be moved "
        "for unlimited distances vertically and horizontally, but not diagonally, "
        "and there must be a free path from their origin to their destination.",
        "nopath"
    },
    {
        HintId::TwoColor,
        "Multi-Colored Pieces",
        "These game pieces fit in every row which contains one of their two "
        "colors, e.g. the green and yellow colored stone will fit in green rows "
        "as well as in yellow rows. These game pieces count towards your score "
        "just as normal pieces would.",
        "twocolor"
    },
    {
        HintId::Joker,
        "Joker",
        "The joker fits into every row just as if it had the same color as the "
        "other pieces in the row. It counts to your score just as normal pieces "
        "would. You cannot build a row of jokers only.",
        "joker"
    },
    {
        HintId::PaintBucket,
        "Paint Bucket",
        "Dissolving a row which contains a paint bucket will give all adjacent "
        "game pieces the same randomly chosen color. Usually this is a great "
        "tool for scoring lots of combos.",
        "bucket"
    },
    {
        HintId::Dynamite,
        "Dynamite Bar",
        "Just like the Joker, the Dynamite Bar can be used as any color to "
        "build a row. However, when it is dissolved, it blows up all balls on "
        "the board that have the same color as the last dissolved row! You only "
        "get the score for the row you dissolved, but the dynamite bar is still "
        "great when the board gets stuffed.",
        "dynamite"
    },
    {
        HintId::Multiplier,
        "Multipliers",
        "Dissolving Multipliers will multiply the score for this move by the "
        "factor displayed. For example, if you remove a line with 5 game pieces "
        "and one of them is a '6x'-Multiplier you will score 6x3=18 points! "
        "Don't waste more than one Multiplier for one row though - it will not "
        "increase your score any further.",
        "multi"
    },
    {
        HintId::Propeller,
        "Fan",
        "The fan is the only game piece that cannot be moved. You can combine it "
        "with any other color, but beware: since the fan will blow other balls "
        "away, it is not easy to get rid of.",
        "fan"
    },
    {
        HintId::Hourglass,
        "Hourglass",
        "The Hourglass occurs in the time-based mode only. It behaves exactly "
        "like a regular joker except that it extends your time by 15 seconds "
        "when being dissolved.",
        "hourglass"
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
    case PieceKind::Empty:
    case PieceKind::Regular:
    case PieceKind::Magnet:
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
    sessionSeenMask_ |= hintBit(id);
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

void HintManager::closeOpenHint(bool applyDontShowAgain) {
    if (openHint_.has_value()) {
        if (applyDontShowAgain) {
            shownMask_ |= hintBit(*openHint_);
        }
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
