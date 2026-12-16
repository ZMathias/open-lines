#pragma once
#include "level.h"

#include <array>
#include <bit>
#include <cstdint>
#include <deque>
#include <iosfwd>
#include <string>
#include <vector>

// 64-bit xoshiro256** PRNG seeded via SplitMix64, with rejection-sampled
// bounded draws to avoid 32-bit LCG modulo bias and lattice correlation.
struct GameRng {
    std::array<uint64_t, 4> s{
        0x9E3779B97F4A7C15ull,
        0xBF58476D1CE4E5B9ull,
        0x94D049BB133111EBull,
        0x369DEA0F31A53F85ull
    };

    static uint64_t splitMix64(uint64_t& x) {
        x += 0x9E3779B97F4A7C15ull;
        uint64_t z = x;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    void seed(uint64_t seedVal) {
        uint64_t x = seedVal;
        for (uint64_t& lane : s) lane = splitMix64(x);
        if ((s[0] | s[1] | s[2] | s[3]) == 0) {
            s[0] = 0x9E3779B97F4A7C15ull;
        }
    }

    void seedState(const std::array<uint64_t, 4>& raw) {
        s = raw;
        if ((s[0] | s[1] | s[2] | s[3]) == 0) seed(1);
    }

    uint64_t next() {
        const uint64_t result = std::rotl(s[1] * 5ull, 7) * 9ull;
        const uint64_t t = s[1] << 17;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = std::rotl(s[3], 45);
        return result;
    }

    // Uniform integer in [0, bound) without modulo bias.
    uint64_t bounded(uint64_t bound) {
        if (bound <= 1) return 0;
        const uint64_t threshold = (uint64_t(0) - bound) % bound;
        uint64_t r = next();
        while (r < threshold) r = next();
        return r % bound;
    }
};

enum class PieceKind {
    Empty,
    Regular,
    TwoColor,
    Joker,
    Dynamite,
    PaintBucket,
    Multiplier,
    Hourglass,
    Propeller,
    Magnet
};

struct Piece {
    PieceKind kind = PieceKind::Empty;
    int color = -1;
    int color2 = -1;
    int mult = 1;
    int handle = 0;

    bool empty() const { return kind == PieceKind::Empty; }
    bool movable() const { return !empty() && kind != PieceKind::Propeller; }
    bool wildcard() const {
        return !empty() && kind != PieceKind::Regular && kind != PieceKind::TwoColor;
    }
    bool matches(int c) const {
        if (empty()) return false;
        if (kind == PieceKind::Regular) return color == c;
        if (kind == PieceKind::TwoColor) return color == c || color2 == c;
        return true;
    }
    bool hasRealColor(int c) const {
        if (kind == PieceKind::Regular) return color == c;
        if (kind == PieceKind::TwoColor) return color == c || color2 == c;
        return false;
    }
};

struct Cell { int x = 0; int y = 0; };

// FivepClones::TDissolvedStructure.  One row found by
// TAbstractBoard::SearchAndDissolveRow / DissolveAndCollectBall.
struct DissolvedStructure {
    std::vector<Cell> cells;
    int color = 0;          // the anchor colour of the run
    bool diagonal = false;
    int maxMultiplier = 1;  // highest 3x/6x/9x joker in the run
};

struct Explosion { int x = 0; int y = 0; float t = 0; };
struct SpawnAnim { int x = 0; int y = 0; float t = 0; };
struct Dissolve { int x = 0; int y = 0; Piece piece; float t = 0; };
struct ScorePopup { int x = 0; int y = 0; int points = 0; float t = 0; int basePoints = 0; int combo = 1; };
struct PropellerPush {
    int fromX = 0, fromY = 0, toX = 0, toY = 0;
    Piece piece;
    float t = 0;
    float duration = 0.25f;
};

class Game {
public:
    enum class Event { Move, Spawn, Clear, Explosion, Combo, Propeller, Magnet, Hourglass, PaintBucket, Invalid, GameOver, TimeoutWarning };
    enum class TurnPhase {
        Idle,
        PostMoveDissolve,
        PostMovePropellers,
        PostMovePropellerAnim,
        Spawning,
        PostSpawnDissolve,
        PostSpawnPropellers,
        PostSpawnPropellerAnim,
    };

    static constexpr int N = 9;

    Game();

    void start(const LevelData& level);

    const LevelData& level() const { return level_; }
    const Piece& at(int x, int y) const { return board_[y][x]; }
    // Shortest 4-connected path through empty cells. Includes the source and
    // target cells. Empty if the move is illegal or unreachable.
    std::vector<Cell> findPath(int fx, int fy, int tx, int ty) const;
    std::vector<Cell> reachableCells(int fx, int fy) const;
    bool canMove(int fx, int fy, int tx, int ty) const;
    bool move(int fx, int fy, int tx, int ty);
    bool canUndo() const {
        return !gameOver_ && !isBusy() && !moveAnim_.active &&
               !undoStack_.empty() && undoLeft_ > 0;
    }
    bool undo();

    void tick(float dt);
    void updateAnimations(float dt);

    int score() const { return score_; }
    int combo() const { return combo_; }
    int moves() const { return moves_; }
    int timeLeft() const { return timeLeft_; }
    int undoLeft() const { return undoLeft_; }
    int nextNewBalls() const { return nextNewBalls_; }
    int currentNewBalls() const { return currentNewBalls_; }
    bool gameOver() const { return gameOver_; }
    bool timeBased() const { return level_.timeBased; }
    const std::vector<Piece>& preview() const { return preview_; }

    // General statistics shown by the original statistics dialog.
    int totalRows() const { return totalRows_; }
    int totalBalls() const { return totalBalls_; }
    int longestRow() const { return longestRow_; }
    int bestCombo() const { return bestCombo_; }
    int highestMoveScore() const { return highestMoveScore_; }
    // Histograms behind the two TChart pages of the statistics form.
    //  rowLengthHistogram()[n] - dissolved rows of length n (0..N)
    //  comboHistogram()[n]     - moves whose final combo multiplier was n
    const std::array<int, N + 1>& rowLengthHistogram() const { return rowLengthHist_; }
    const std::array<int, 33>& comboHistogram() const { return comboHist_; }

    const std::vector<Explosion>& explosions() const { return explosions_; }
    const std::vector<Dissolve>& dissolves() const { return dissolves_; }
    const std::vector<ScorePopup>& scorePopups() const { return scorePopups_; }
    const std::vector<PropellerPush>& propellerPushes() const { return propellerPushes_; }
    const std::vector<SpawnAnim>& spawnAnims() const { return spawnAnims_; }

    struct MoveAnim {
        bool active = false;
        float t = 0;
        float duration = 0.16f;
        int fx = 0, fy = 0, tx = 0, ty = 0;
        Piece piece;
        std::vector<Cell> path;
    };
    const MoveAnim& moveAnim() const { return moveAnim_; }
    bool isBusy() const { return pendingMove_ || turnPhase_ != TurnPhase::Idle || !propellerPushes_.empty(); }
    TurnPhase turnPhase() const { return turnPhase_; }

    std::vector<Event> takeEvents();
    std::vector<PieceKind> drainQueuedSpecials();

    // Persist a resumable game.  The format is deliberately textual so a
    // half-written autosave can be detected and rejected on load.
    bool saveState(std::ostream& out) const;
    bool loadState(std::istream& in);

    // For tests / tooling / startup entropy.
    void seedRandom();
    void setSeed(uint32_t seed);
    uint32_t seed() const { return seed_; }
    void debugClearBoard();
    void debugSet(int x, int y, const Piece& p) { board_[y][x] = p; }
    void debugSetLevel(const LevelData& level) { level_ = level; }
    bool debugResolve() { moveScoreAccum_ = 0; return searchAndDissolveRows(); }

private:
    struct UndoState {
        Piece board[N][N];
        int score = 0;
        int combo = 0;
        int moves = 0;
        int timeLeft = 0;
        int undoLeft = 0;
        int currentNewBalls = 0;
        int nextNewBalls = 0;
        int stepsBallInc = 0;
        int nextStepsBallInc = 0;
        int totalRows = 0;
        int totalBalls = 0;
        int longestRow = 0;
        int bestCombo = 0;
        int highestMoveScore = 0;
        std::array<int, N + 1> rowLengthHist{};
        std::array<int, 33> comboHist{};
        std::vector<Piece> preview;
        GameRng rng;
        float timeAccum = 0;
        bool gameOver = false;
        bool comboClearedThisMove = false;
    };

    static int maxInstancesOnBoard(PieceKind kind);
    int countOnBoard(const Piece& p) const;
    int allocateRandomHandle();
    Piece spawnPiece();
    void fillPreview(int count);
    bool bfsReach(int fx, int fy, int tx, int ty) const;
    void placeStartBalls();
    void placeOnRandomEmpty(const Piece& p);
    void resetSchedule();
    void advanceSchedule();
    void spawnFromQueue();
    void spawnAndRefill();
    void spawnWave();
    int emptyCellCount() const;
    int refillCount(int base, int empty) const;
    // Original: TAbstractBoard::SearchAndDissolveRow (0x0051731c) and
    // TAbstractBoard::DissolveAndCollectBall (0x00517ed8).
    std::vector<DissolvedStructure> collectDissolvedStructures() const;
    bool searchAndDissolveRows();
    // Called when the move animation reaches its destination. Keeping match
    // resolution here makes clears happen on arrival instead of mid-flight.
    void finishMove();
    void stepTurn();
    void collectPendingPropellers();
    bool stepNextPropeller(bool postSpawn);
    void endMoveStatistics();
    void paintBucketSetState(const Cell& cell);
    bool propellerProcessAction(const Cell& f);
    bool magnetProcessAction(const Cell& f);
    int getMostFrequentColor(const std::vector<Cell>& cells) const;
    int randomBallColor();
    void addExplosion(int x, int y);
    bool boardFull() const;

    static int baseScore(int length, bool diagonal);
    static int rowTimeBonus(int totalBalls);
    static int comboTimeBonus(int combo);

    LevelData level_;
    Piece board_[N][N];
    int score_ = 0;
    int combo_ = 0;
    int moves_ = 0;
    int timeLeft_ = 0;
    int undoLeft_ = 0;
    int totalRows_ = 0;
    int totalBalls_ = 0;
    int longestRow_ = 0;
    int bestCombo_ = 0;
    int highestMoveScore_ = 0;
    std::array<int, N + 1> rowLengthHist_{};
    std::array<int, 33> comboHist_{};
    bool gameOver_ = false;

    int currentNewBalls_ = 2;
    int nextNewBalls_ = 2;
    int stepsBallInc_ = 0;
    int nextStepsBallInc_ = 0;

    std::vector<Piece> preview_;
    // deque, not vector: UndoState is large and the undo stack must not
    // relocate entries while a move is being recorded.
    std::deque<UndoState> undoStack_;
    std::vector<Explosion> explosions_;
    std::vector<Dissolve> dissolves_;
    std::vector<ScorePopup> scorePopups_;
    std::vector<PropellerPush> propellerPushes_;
    std::vector<SpawnAnim> spawnAnims_;
    int lastMoveToX_ = -1;
    int lastMoveToY_ = -1;
    std::vector<Event> events_;
    MoveAnim moveAnim_;
    bool pendingMove_ = false;
    TurnPhase turnPhase_ = TurnPhase::Idle;
    int propellerCursor_ = 0;
    std::vector<Cell> pendingPropellers_;
    bool propellersActedInPass_ = false;
    bool didClearThisMove_ = false;
    bool comboClearedThisMove_ = false;
    int moveScoreAccum_ = 0;
    int spawnRefillGuards_ = 0;
    std::vector<PieceKind> queuedSpecials_;

    GameRng rng_;
    uint32_t seed_ = 1;
    float timeAccum_ = 0;

    // The original floods a fixed 9x9 board; keep the BFS scratch here so a
    // hover preview does not allocate a queue and two grids every frame.
    mutable std::array<uint8_t, N * N> bfsSeen_{};
    mutable std::array<int8_t, N * N> bfsPrev_{};
    mutable std::array<Cell, N * N> bfsQueue_{};
};
