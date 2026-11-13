#pragma once
#include "level.h"

#include <array>
#include <deque>
#include <iosfwd>
#include <random>
#include <string>
#include <vector>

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
struct ScorePopup { int x = 0; int y = 0; int points = 0; float t = 0; };
struct PropellerPush {
    int fromX = 0, fromY = 0, toX = 0, toY = 0;
    Piece piece;
    float t = 0;
    float duration = 0.25f;
};

class Game {
public:
    enum class Event { Move, Spawn, Clear, Explosion, Combo, Propeller, Hourglass, PaintBucket, Invalid, GameOver };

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

    std::vector<Event> takeEvents();

    // Persist a resumable game.  The format is deliberately textual so a
    // half-written autosave can be detected and rejected on load.
    bool saveState(std::ostream& out) const;
    bool loadState(std::istream& in);

    // For tests / tooling.
    void setSeed(uint32_t seed);
    uint32_t seed() const { return seed_; }
    void debugClearBoard();
    void debugSet(int x, int y, const Piece& p) { board_[y][x] = p; }
    void debugSetLevel(const LevelData& level) { level_ = level; }
    bool debugResolve() { return searchAndDissolveRows(); }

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
        std::vector<Piece> preview;
        std::mt19937 rng;
        float timeAccum = 0;
        bool gameOver = false;
    };

    Piece spawnPiece();
    void fillPreview(int count);
    void placeStartBalls();
    void placeOnRandomEmpty(const Piece& p);
    void resetSchedule();
    void advanceSchedule();
    void spawnFromQueue();
    void spawnAndRefill();
    int emptyCellCount() const;
    int refillCount(int base, int empty) const;
    // Original: TAbstractBoard::SearchAndDissolveRow (0x0051731c) and
    // TAbstractBoard::DissolveAndCollectBall (0x00517ed8).
    std::vector<DissolvedStructure> collectDissolvedStructures() const;
    bool searchAndDissolveRows();
    // Called when the move animation reaches its destination. Keeping match
    // resolution here makes clears happen on arrival instead of mid-flight.
    void finishMove();
    void paintBucketSetState(const Cell& cell);
    void propellerDissolve(const Cell& cell);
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

    std::mt19937 rng_;
    uint32_t seed_ = 1;
    float timeAccum_ = 0;
};
