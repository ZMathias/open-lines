#include "game.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <istream>
#include <ostream>
#include <random>
#include <set>
#include <utility>

namespace {
constexpr int kPreviewSize = 9;   // MAX_NEXTBALLS

void writePiece(std::ostream& out, const Piece& p) {
    out << int(p.kind) << ' ' << p.color << ' ' << p.color2 << ' ' << p.mult << '\n';
}

void writeRng(std::ostream& out, const GameRng& rng) {
    out << "rng " << rng.s[0] << ' ' << rng.s[1] << ' ' << rng.s[2] << ' ' << rng.s[3] << '\n';
}

bool readRng(std::istream& in, int version, GameRng& rng) {
    std::string label;
    if (!(in >> label) || label != "rng") return false;
    if (version >= 6) {
        std::array<uint64_t, 4> state{};
        if (!(in >> state[0] >> state[1] >> state[2] >> state[3])) return false;
        if ((state[0] | state[1] | state[2] | state[3]) == 0) return false;
        rng.seedState(state);
        return true;
    }
    uint64_t legacyState = 0;
    if (!(in >> legacyState)) return false;
    rng.seed(legacyState ? legacyState : 1);
    return true;
}

bool readPiece(std::istream& in, Piece& p) {
    int kind = 0;
    if (!(in >> kind >> p.color >> p.color2 >> p.mult)) return false;
    p.kind = static_cast<PieceKind>(std::clamp(kind, 0, int(PieceKind::Magnet)));
    switch (p.kind) {
        case PieceKind::Regular:
            p.color = std::clamp(p.color, 0, 8);
            p.color2 = -1;
            p.mult = 1;
            break;
        case PieceKind::TwoColor:
            p.color = std::clamp(p.color, 0, 8);
            p.color2 = std::clamp(p.color2, 0, 8);
            p.mult = 1;
            break;
        case PieceKind::Multiplier:
            if (p.mult != 3 && p.mult != 6 && p.mult != 9) p.mult = 3;
            p.color = -1;
            p.color2 = -1;
            break;
        default:
            p.color = -1;
            p.color2 = -1;
            p.mult = 1;
            break;
    }
    return true;
}

void writeBoard(std::ostream& out, const Piece (&board)[Game::N][Game::N]) {
    for (int y = 0; y < Game::N; ++y)
        for (int x = 0; x < Game::N; ++x)
            writePiece(out, board[y][x]);
}

bool readBoard(std::istream& in, Piece (&board)[Game::N][Game::N]) {
    for (int y = 0; y < Game::N; ++y)
        for (int x = 0; x < Game::N; ++x)
            if (!readPiece(in, board[y][x])) return false;
    return true;
}
} // namespace

Game::Game() {
    seedRandom();
    for (auto& row : board_) for (auto& p : row) p = Piece{};
}

void Game::seedRandom() {
    std::random_device rd;
    const uint64_t tSteady = uint64_t(std::chrono::steady_clock::now().time_since_epoch().count());
    const uint64_t tSystem = uint64_t(std::chrono::system_clock::now().time_since_epoch().count());
    std::array<uint64_t, 4> raw{};
    for (size_t i = 0; i < raw.size(); ++i) {
        uint64_t w = (uint64_t(rd()) << 32) | uint64_t(rd());
        w ^= GameRng::splitMix64(w) ^ tSteady ^ (tSystem + i * 0x9E3779B97F4A7C15ull);
        raw[i] = w;
    }
    rng_.seedState(raw);
    seed_ = uint32_t(raw[0] != 0 ? raw[0] : 1);
}

void Game::setSeed(uint32_t seed) {
    seed_ = seed;
    rng_.seed(seed_);
}

void Game::debugClearBoard() {
    for (auto& row : board_) for (auto& p : row) p = Piece{};
}

void Game::start(const LevelData& level) {
    level_ = level;
    level_.regularColors = std::clamp(level_.regularColors, 1, 9);
    level_.minimumRowSize = std::clamp(level_.minimumRowSize, 2, N);
    level_.startBalls = std::clamp(level_.startBalls, 0, N * N - 1);
    level_.startNewBallsPerMove = std::clamp(level_.startNewBallsPerMove, 0, kPreviewSize);
    level_.startUndo = std::max(0, level_.startUndo);
    level_.startTimeLeft = std::max(0, level_.startTimeLeft);
    level_.increaseNMoves = std::max(0, level_.increaseNMoves);
    level_.startStepsToNextBallIncrease = std::max(0, level_.startStepsToNextBallIncrease);
    level_.startNextStepsToNextBallIncrease = std::max(0, level_.startNextStepsToNextBallIncrease);
    level_.jokerProb = std::clamp(level_.jokerProb, 0, 100);
    level_.twoColorProb = std::clamp(level_.twoColorProb, 0, 100);
    level_.bucketProb = std::clamp(level_.bucketProb, 0, 100);
    level_.dynamiteProb = std::clamp(level_.dynamiteProb, 0, 100);
    level_.multiplicatorProb = std::clamp(level_.multiplicatorProb, 0, 100);
    level_.propellerProb = std::clamp(level_.propellerProb, 0, 100);
    level_.hourglassProb = std::clamp(level_.hourglassProb, 0, 100);
    level_.magnetProb = std::clamp(level_.magnetProb, 0, 100);
    // StartNewGame does not reseed: the original seeds once at process start
    // and every new game continues the same sequence.

    for (auto& row : board_) for (auto& p : row) p = Piece{};

    score_ = 0;
    combo_ = 0;
    moves_ = 0;
    undoLeft_ = level_.startUndo;
    totalRows_ = 0;
    totalBalls_ = 0;
    longestRow_ = 0;
    bestCombo_ = 0;
    highestMoveScore_ = 0;
    rowLengthHist_.fill(0);
    comboHist_.fill(0);
    gameOver_ = false;
    timeLeft_ = level_.startTimeLeft;
    timeAccum_ = 0;
    currentNewBalls_ = level_.startNewBallsPerMove;
    nextNewBalls_ = level_.startNewBallsPerMove;
    resetSchedule();

    preview_.clear();
    undoStack_.clear();
    explosions_.clear();
    dissolves_.clear();
    scorePopups_.clear();
    propellerPushes_.clear();
    spawnAnims_.clear();
    lastMoveToX_ = lastMoveToY_ = -1;
    events_.clear();
    moveAnim_ = MoveAnim{};
    pendingMove_ = false;
    turnPhase_ = TurnPhase::Idle;
    propellerCursor_ = 0;
    pendingPropellers_.clear();
    propellersActedInPass_ = false;
    didClearThisMove_ = false;
    comboClearedThisMove_ = false;
    moveScoreAccum_ = 0;
    spawnRefillGuards_ = 0;
    queuedSpecials_.clear();

    placeStartBalls();
    if (level_.startBalls > 0 && searchAndDissolveRows()) {
        // Resolve any accidental initial rows cleanly on turn 0 (TFivepGame__StartNewGame
        // enters state 1) without crediting initial points/stats/countdown delta.
        score_ = 0;
        combo_ = 0;
        totalRows_ = 0;
        totalBalls_ = 0;
        longestRow_ = 0;
        bestCombo_ = 0;
        highestMoveScore_ = 0;
        rowLengthHist_.fill(0);
        comboHist_.fill(0);
        timeLeft_ = level_.startTimeLeft;
        comboClearedThisMove_ = false;
        moveScoreAccum_ = 0;
        explosions_.clear();
        dissolves_.clear();
        scorePopups_.clear();
        events_.clear();
        events_.push_back(Event::Spawn);
    }
    // StartNewGame finishes by generating exactly nextNewBalls preview balls.
    fillPreview(nextNewBalls_);
}

void Game::resetSchedule() {
    currentNewBalls_ = level_.startNewBallsPerMove;
    nextNewBalls_ = level_.startNewBallsPerMove;
    if (level_.increaseNMoves <= 0) {
        stepsBallInc_ = 0;
        nextStepsBallInc_ = 0;
        return;
    }
    stepsBallInc_ = level_.startStepsToNextBallIncrease;
    nextStepsBallInc_ = level_.startNextStepsToNextBallIncrease;
    if (nextStepsBallInc_ == 0) nextStepsBallInc_ = level_.increaseNMoves;
    if (stepsBallInc_ == 0) stepsBallInc_ = level_.increaseNMoves - 1;
}

void Game::advanceSchedule() {
    if (level_.increaseNMoves <= 0) return;
    if (stepsBallInc_ <= 0) {
        stepsBallInc_ = nextStepsBallInc_;
        nextNewBalls_ = std::min(kPreviewSize, currentNewBalls_ + 1);
        nextStepsBallInc_ = std::max(0, nextStepsBallInc_ - 1);
        if (stepsBallInc_ <= 0) {
            nextStepsBallInc_ = level_.increaseNMoves;
            stepsBallInc_ = level_.increaseNMoves;
            currentNewBalls_ = std::min(kPreviewSize, currentNewBalls_ + 1);
        }
    } else {
        stepsBallInc_ -= 1;
        nextNewBalls_ = std::min(kPreviewSize, currentNewBalls_);
    }
}

Piece Game::spawnPiece() {
    // Original: TFivepLevel::InitializeBallFactory weights (0x004e77c4).
    //
    //   regular colours : 2000 / regularColors each (total 2000)
    //   joker           : jokerProb * 10
    //   two-colour      : twoColorProb * 10 per variant (3 variants)
    //   multiplicator   : (multiplicatorProb * 10) / 3 per variant
    //   bucket/dynamite/propeller/hourglass/magnet : prob * 10
    struct Entry { Piece p; int weight; };
    std::vector<Entry> table;

    const int colours = std::clamp(level_.regularColors, 1, 9);
    const int regularWeight = 2000 / colours;
    for (int c = 0; c < colours; ++c) {
        Piece p; p.kind = PieceKind::Regular; p.color = c;
        table.push_back({p, regularWeight});
    }

    auto add = [&](PieceKind kind, int weight, int color = -1, int color2 = -1, int mult = 1) {
        if (weight <= 0) return;
        Piece p; p.kind = kind; p.color = color; p.color2 = color2; p.mult = mult;
        table.push_back({p, weight});
    };

    add(PieceKind::Joker, std::clamp(level_.jokerProb, 0, 100) * 10);

    // Colour order in the original: 0 black, 1 blue, 2 red, 3 white,
    // 4 yellow, 5 green, 6 orange, 7 lblue, 8 purple.
    static const int pairs[3][2] = {{1, 3}, {2, 6}, {5, 4}}; // blue/white, red/orange, green/yellow
    for (const auto& pair : pairs) {
        add(PieceKind::TwoColor, std::clamp(level_.twoColorProb, 0, 100) * 10, pair[0], pair[1]);
    }

    const int multWeight = (std::clamp(level_.multiplicatorProb, 0, 100) * 10) / 3;
    add(PieceKind::Multiplier, multWeight, -1, -1, 3);
    add(PieceKind::Multiplier, multWeight, -1, -1, 6);
    add(PieceKind::Multiplier, multWeight, -1, -1, 9);

    add(PieceKind::PaintBucket, std::clamp(level_.bucketProb, 0, 100) * 10);
    add(PieceKind::Dynamite, std::clamp(level_.dynamiteProb, 0, 100) * 10);
    add(PieceKind::Propeller, std::clamp(level_.propellerProb, 0, 100) * 10);
    add(PieceKind::Hourglass, std::clamp(level_.hourglassProb, 0, 100) * 10);
    add(PieceKind::Magnet, std::clamp(level_.magnetProb, 0, 100) * 10);

    int64_t total = 0;
    for (const auto& e : table) total += int64_t(e.weight);
    if (total <= 0) {
        Piece p; p.kind = PieceKind::Regular; p.color = 0;
        return p;
    }

    // Original: TBallFactory::CreateNewBall (0x004be7c0) board-cap rejection.
    // Rejected candidates consume GameRng draws before rolling again.
    Piece chosen = table.front().p;
    int attempts = 0;
    bool capped = false;
    do {
        int64_t roll = int64_t(rng_.bounded(uint64_t(total))) + 1;
        chosen = table.front().p;
        for (const auto& e : table) {
            roll -= int64_t(e.weight);
            if (roll <= 0) {
                chosen = e.p;
                break;
            }
        }
        capped = maxInstancesOnBoard(chosen.kind) <= countOnBoard(chosen);
    } while (capped && ++attempts < 1024);
    if (capped) {
        Piece fallback;
        fallback.kind = PieceKind::Regular;
        fallback.color = 0;
        return fallback;
    }
    return chosen;
}

// Original: TPropellerJoker::+0x54 (0x004df624) returns 2;
// Magnet shares the same board cap (2) so custom max-weight runs stay balanced.
int Game::maxInstancesOnBoard(PieceKind kind) {
    return (kind == PieceKind::Propeller || kind == PieceKind::Magnet) ? 2 : 10000;
}

// Original: TAbstractBoard::CountMatchingInstances (0x00519680) matches by class kind.
int Game::countOnBoard(const Piece& p) const {
    if (p.empty()) return 0;
    int count = 0;
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            if (board_[y][x].kind == p.kind) ++count;
        }
    }
    return count;
}

// Original: TBallList::GetRandomFreeHandle(250, 2000) (0x004e17d4).
// Draws uniformly per generated ball into [250, 1998], retrying active collisions.
int Game::allocateRandomHandle() {
    for (int attempt = 0; attempt < 256; ++attempt) {
        const int candidate = 250 + int(rng_.bounded(1749));
        bool used = false;
        for (int y = 0; y < N && !used; ++y) {
            for (int x = 0; x < N; ++x) {
                if (!board_[y][x].empty() && board_[y][x].handle == candidate) {
                    used = true;
                    break;
                }
            }
        }
        for (const Piece& qp : preview_) {
            if (used) break;
            if (!qp.empty() && qp.handle == candidate) used = true;
        }
        if (!used) return candidate;
    }
    return 250;
}

void Game::fillPreview(int count) {
    // Original: TPreviewBallBuffer::Refill (0x004b2d5c) -> TriggerHint (0x004e17d4).
    for (int i = 0; i < count; ++i) {
        Piece p = spawnPiece();
        p.handle = allocateRandomHandle();
        if (p.kind != PieceKind::Regular) {
            queuedSpecials_.push_back(p.kind);
        }
        preview_.push_back(p);
    }
}

int Game::emptyCellCount() const {
    int n = 0;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            if (board_[y][x].empty()) ++n;
    return n;
}

void Game::placeOnRandomEmpty(const Piece& p) {
    // BoardGetRandomFreeField: uniform over the current empty cells, no
    // rejection rules and no row/column bias.
    std::vector<Cell> free;
    free.reserve(N * N);
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            if (board_[y][x].empty()) free.push_back({x, y});
    if (free.empty()) return;
    const Cell c = free[size_t(rng_.bounded(uint64_t(free.size())))];
    board_[c.y][c.x] = p;
    spawnAnims_.push_back({c.x, c.y, 0});
}

void Game::placeStartBalls() {
    // Original StartNewGame (0x0049f788): Refill(startBalls) into the queue
    // while the board is empty, then InjectPreview() LIFO onto random free cells.
    if (level_.startBalls <= 0) return;
    fillPreview(level_.startBalls);
    spawnFromQueue();
}

void Game::spawnFromQueue() {
    // InjectBalls pops the queue from the back and stops when the board is
    // full, leaving any leftovers queued.
    bool injected = false;
    while (!preview_.empty()) {
        std::vector<Cell> free;
        free.reserve(N * N);
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                if (board_[y][x].empty()) free.push_back({x, y});
        if (free.empty()) break;
        const Cell c = free[size_t(rng_.bounded(uint64_t(free.size())))];
        Piece p = preview_.back();
        preview_.pop_back();
        board_[c.y][c.x] = p;
        spawnAnims_.push_back({c.x, c.y, 0});
        injected = true;
    }
    // One plop for the whole injection batch, matching FUN_004aa360.
    if (injected) events_.push_back(Event::Spawn);
}

int Game::refillCount(int base, int empty) const {
    // FUN_004aa360's near-full-board throttle.
    int count = base;
    if (empty <= 8) count -= (count > 2) ? 2 : 1;
    else if (count > 2 && empty <= 32) count -= 1;
    return std::clamp(count, 0, kPreviewSize);
}

void Game::spawnAndRefill() {
    // The throttle uses the empty count *before* the queue drains.
    const int count = refillCount(nextNewBalls_, emptyCellCount());
    spawnFromQueue();
    fillPreview(count);
}

void Game::spawnWave() {
    spawnAndRefill();
}

bool Game::bfsReach(int fx, int fy, int tx, int ty) const {
    if (fx < 0 || fy < 0 || tx < 0 || ty < 0 || fx >= N || fy >= N || tx >= N || ty >= N) return false;
    if (fx == tx && fy == ty) return false;
    const Piece& source = board_[fy][fx];
    if (source.empty() || !source.movable()) return false;
    if (!board_[ty][tx].empty()) return false;

    // The original game floods the connected empty fields and reconstructs the
    // shortest path. 4-connected, no diagonals.  The scratch arrays live on the
    // game object, so a per-frame hover check performs no heap work.
    static const int dx[4] = {0, 1, 0, -1}; // N, E, S, W
    static const int dy[4] = {-1, 0, 1, 0};

    bfsSeen_.fill(0);
    int head = 0;
    int tail = 0;
    const int sourceIndex = fy * N + fx;
    bfsSeen_[sourceIndex] = 1;
    bfsPrev_[sourceIndex] = -1;
    bfsQueue_[tail++] = {fx, fy};

    while (head < tail) {
        const Cell c = bfsQueue_[head++];
        if (c.x == tx && c.y == ty) return true;
        for (int d = 0; d < 4; ++d) {
            const int nx = c.x + dx[d];
            const int ny = c.y + dy[d];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            const int ni = ny * N + nx;
            if (bfsSeen_[ni] || !board_[ny][nx].empty()) continue;
            bfsSeen_[ni] = 1;
            bfsPrev_[ni] = int8_t(c.y * N + c.x);
            bfsQueue_[tail++] = {nx, ny};
        }
    }
    return false;
}

std::vector<Cell> Game::findPath(int fx, int fy, int tx, int ty) const {
    if (!bfsReach(fx, fy, tx, ty)) return {};

    std::vector<Cell> path;
    path.reserve(16);
    int index = ty * N + tx;
    while (index >= 0) {
        path.push_back({index % N, index / N});
        index = bfsPrev_[index];
    }
    std::reverse(path.begin(), path.end());
    return path;
}

std::vector<Cell> Game::reachableCells(int fx, int fy) const {
    std::vector<Cell> result;
    if (fx < 0 || fy < 0 || fx >= N || fy >= N) return result;
    const Piece& source = board_[fy][fx];
    if (source.empty() || !source.movable()) return result;

    static const int dx[4] = {0, 1, 0, -1};
    static const int dy[4] = {-1, 0, 1, 0};
    bfsSeen_.fill(0);
    int head = 0;
    int tail = 0;
    const int sourceIndex = fy * N + fx;
    bfsSeen_[sourceIndex] = 1;
    bfsQueue_[tail++] = {fx, fy};

    while (head < tail) {
        const Cell c = bfsQueue_[head++];
        for (int d = 0; d < 4; ++d) {
            const int nx = c.x + dx[d];
            const int ny = c.y + dy[d];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            const int ni = ny * N + nx;
            if (bfsSeen_[ni] || !board_[ny][nx].empty()) continue;
            bfsSeen_[ni] = 1;
            result.push_back({nx, ny});
            bfsQueue_[tail++] = {nx, ny};
        }
    }
    return result;
}

bool Game::canMove(int fx, int fy, int tx, int ty) const {
    return bfsReach(fx, fy, tx, ty);
}

std::vector<DissolvedStructure> Game::collectDissolvedStructures() const {
    // Original: TAbstractBoard::SearchAndDissolveRow (0x0051731c) &
    // DissolveAndCollectBall (0x00517ed8) via FitsTogetherWith (vtable +0x44).
    // Each walk commits to a single concrete base colour (so a TwoColor ball
    // cannot bridge two different colours into one run or duplicate collinear runs).
    std::vector<DissolvedStructure> structures;
    std::vector<std::vector<int>> seen;

    static const int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    auto fitsColor = [](int c, const Piece& p) {
        if (p.empty()) return false;
        if (p.wildcard()) return true;
        return p.matches(c);
    };

    for (int sy = 0; sy < N; ++sy) {
        for (int sx = 0; sx < N; ++sx) {
            const Piece& anchor = board_[sy][sx];
            if (anchor.empty() || anchor.wildcard()) continue;

            int colors[2] = {anchor.color, -1};
            int colorCount = 1;
            if (anchor.kind == PieceKind::TwoColor && anchor.color2 != anchor.color) {
                colors[1] = anchor.color2;
                colorCount = 2;
            }

            for (int ci = 0; ci < colorCount; ++ci) {
                const int targetColor = colors[ci];
                if (targetColor < 0) continue;

                for (const auto& dir : dirs) {
                    const int dx = dir[0], dy = dir[1];
                    std::vector<Cell> run{{sx, sy}};

                    for (int cx = sx + dx, cy = sy + dy; cx >= 0 && cx < N && cy >= 0 && cy < N;
                         cx += dx, cy += dy) {
                        const Piece& p = board_[cy][cx];
                        if (!fitsColor(targetColor, p)) break;
                        run.push_back({cx, cy});
                    }

                    std::vector<Cell> back;
                    for (int cx = sx - dx, cy = sy - dy; cx >= 0 && cx < N && cy >= 0 && cy < N;
                         cx -= dx, cy -= dy) {
                        const Piece& p = board_[cy][cx];
                        if (!fitsColor(targetColor, p)) break;
                        back.push_back({cx, cy});
                    }
                    for (auto it = back.rbegin(); it != back.rend(); ++it) run.insert(run.begin(), *it);

                    if (int(run.size()) < std::max(2, level_.minimumRowSize)) continue;

                    std::vector<int> key;
                    key.reserve(run.size());
                    for (const Cell& c : run) key.push_back(c.y * N + c.x);
                    std::sort(key.begin(), key.end());
                    if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue;
                    seen.push_back(key);

                    DissolvedStructure s;
                    s.cells = std::move(run);
                    s.color = targetColor;
                    s.diagonal = (dx != 0 && dy != 0);
                    for (const Cell& c : s.cells) {
                        const Piece& p = board_[c.y][c.x];
                        if (p.kind == PieceKind::Multiplier)
                            s.maxMultiplier = std::max(s.maxMultiplier, p.mult);
                    }
                    structures.push_back(std::move(s));
                }
            }
        }
    }

    return structures;
}

int Game::baseScore(int length, bool diagonal) {
    if (length <= 0) return 0;
    const int effectiveLen = length + (diagonal ? 1 : 0);
    int points = 3;
    for (int i = 2; i < effectiveLen - 3; ++i) {
        points += i;
    }
    return points;
}

int Game::rowTimeBonus(int totalBalls) {
    // TFivepStatistics::UpdateScore uses a fixed 10-entry table indexed by
    // the total number of balls dissolved in the move (capped at 9).
    static const int table[10] = {0, 0, 0, 0, 0, 0, 4, 9, 15, 25};
    return table[std::clamp(totalBalls, 0, 9)];
}

int Game::comboTimeBonus(int combo) {
    // Second table, indexed by the combo counter (capped at 7).
    static const int table[8] = {0, 0, 4, 9, 15, 25, 35, 50};
    if (combo <= 1) return 0;
    return table[std::clamp(combo, 0, 7)];
}

void Game::addExplosion(int x, int y) {
    explosions_.push_back({x, y, 0});
}

int Game::getMostFrequentColor(const std::vector<Cell>& cells) const {
    // TDissolvedStructure::GetMostFrequentColor counts both colours of every
    // coloured ball in the structure and returns the first maximum.
    int counts[9] = {};
    for (const Cell& c : cells) {
        const Piece& p = board_[c.y][c.x];
        if (p.kind == PieceKind::Regular) {
            ++counts[std::clamp(p.color, 0, 8)];
        } else if (p.kind == PieceKind::TwoColor) {
            ++counts[std::clamp(p.color, 0, 8)];
            ++counts[std::clamp(p.color2, 0, 8)];
        }
    }
    int best = 0;
    for (int i = 1; i < 9; ++i) if (counts[i] > counts[best]) best = i;
    return best;
}

int Game::randomBallColor() {
    // TFivepLevel::RandomBallColor: uniform across (regularColors - 1).
    const int n = std::max(1, level_.regularColors);
    if (n <= 1) return 0;
    return int(rng_.bounded(uint64_t(n - 1)));
}

void Game::paintBucketSetState(const Cell& b) {
    // TPaintBucketJoker::SetState with an initial recursion depth of 1
    // repaints the whole 5x5 square around the bucket. Only coloured balls
    // are affected; jokers and other specials keep their identity.
    const int newColor = randomBallColor();
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) {
            if (dx == 0 && dy == 0) continue;
            const int x = b.x + dx, y = b.y + dy;
            if (x < 0 || y < 0 || x >= N || y >= N) continue;
            Piece& p = board_[y][x];
            if (p.kind == PieceKind::Regular) {
                p.color = newColor;
                p.color2 = -1;
            } else if (p.kind == PieceKind::TwoColor) {
                // TPaintBucketJoker__RepaintNeighbors (0x0041979c) writes only
                // +0x1e8 (color) and leaves +0x1f0 (secondcolor) untouched;
                // BoardRenderer composites non-canonical pairs honestly.
                p.color = newColor;
            }
        }
    }
}

// Original: TPropellerJoker::ProcessAction (0x00419f90) with
// TQuadDirectionHelper::NextAxis (0x00425ff4) and TQuadBoardTopology (0x004bd5dc).
// Iterates axis pairs (0,4), (4,0), (1,5), (5,1) -> orthogonal rays N, S, W, E only.
// Slides the nearest ball along the first active ray to the farthest empty cell.
bool Game::propellerProcessAction(const Cell& f) {
    static constexpr int dx[4] = {0, 0, -1, 1}; // N (0), S (4), W (1), E (5)
    static constexpr int dy[4] = {-1, 1, 0, 0};
    for (int d = 0; d < 4; ++d) {
        int x = f.x + dx[d], y = f.y + dy[d];
        while (x >= 0 && y >= 0 && x < N && y < N && board_[y][x].empty()) {
            x += dx[d]; y += dy[d];
        }
        if (x < 0 || y < 0 || x >= N || y >= N) continue;

        const int ballX = x, ballY = y;
        x += dx[d]; y += dy[d];
        int lastX = -1, lastY = -1;
        while (x >= 0 && y >= 0 && x < N && y < N && board_[y][x].empty()) {
            lastX = x; lastY = y;
            x += dx[d]; y += dy[d];
        }
        if (lastX < 0) continue; // no room to blow it away

        Piece p = board_[ballY][ballX];
        board_[lastY][lastX] = p;
        board_[ballY][ballX] = Piece{};
        if (p.kind == PieceKind::Propeller || p.kind == PieceKind::Magnet) {
            for (size_t pi = size_t(propellerCursor_); pi < pendingPropellers_.size(); ++pi) {
                if (pendingPropellers_[pi].x == ballX && pendingPropellers_[pi].y == ballY) {
                    pendingPropellers_[pi] = Cell{lastX, lastY};
                }
            }
        }
        lastMoveToX_ = lastX;
        lastMoveToY_ = lastY;
        const int dist = std::max(std::abs(lastX - ballX), std::abs(lastY - ballY));
        // TPropellerJoker::ProcessAction (0x00419f90) starts a TMovingMotor through
        // FUN_00419acc/FUN_004899d4 at 0.10 s/cell and emits fan.ogg (Event::Propeller).
        propellerPushes_.push_back({ballX, ballY, lastX, lastY, p, 0,
                                    0.10f * float(std::max(1, dist))});
        events_.push_back(Event::Propeller);
        return true; // returns on the first successful blow
    }
    return false;
}

// Symmetric counterpart to TPropellerJoker::ProcessAction along N, S, W, E rays.
// Pulls the nearest piece across an open gap directly adjacent to the magnet.
bool Game::magnetProcessAction(const Cell& f) {
    static constexpr int dx[4] = {0, 0, -1, 1}; // N, S, W, E
    static constexpr int dy[4] = {-1, 1, 0, 0};
    for (int d = 0; d < 4; ++d) {
        const int adjX = f.x + dx[d];
        const int adjY = f.y + dy[d];
        if (adjX < 0 || adjY < 0 || adjX >= N || adjY >= N) continue;
        if (!board_[adjY][adjX].empty()) continue;

        int x = adjX + dx[d];
        int y = adjY + dy[d];
        while (x >= 0 && y >= 0 && x < N && y < N && board_[y][x].empty()) {
            x += dx[d];
            y += dy[d];
        }
        if (x < 0 || y < 0 || x >= N || y >= N) continue;

        const int ballX = x;
        const int ballY = y;
        Piece p = board_[ballY][ballX];
        if (!p.movable()) continue; // never pull immovable pieces (e.g. Fan)
        board_[adjY][adjX] = p;
        board_[ballY][ballX] = Piece{};
        if (p.kind == PieceKind::Magnet) {
            for (size_t pi = size_t(propellerCursor_); pi < pendingPropellers_.size(); ++pi) {
                if (pendingPropellers_[pi].x == ballX && pendingPropellers_[pi].y == ballY) {
                    pendingPropellers_[pi] = Cell{adjX, adjY};
                }
            }
        }
        lastMoveToX_ = adjX;
        lastMoveToY_ = adjY;
        const int dist = std::max(std::abs(adjX - ballX), std::abs(adjY - ballY));
        propellerPushes_.push_back({ballX, ballY, adjX, adjY, p, 0,
                                    0.10f * float(std::max(1, dist))});
        events_.push_back(Event::Magnet);
        return true;
    }
    return false;
}

// Original: TFivepGame::ResolveDissolveAndScore (0x004a2a7c) &
// TFivepStatistics::RecordRowLengths (0x004c0bd4).
bool Game::searchAndDissolveRows() {
    int totalBalls = 0;
    int sumBase = 0;
    int rowsThisMove = 0;
    bool any = false;
    bool anyExploded = false;

    std::vector<DissolvedStructure> structures = collectDissolvedStructures();
    while (!structures.empty()) {
        any = true;
        rowsThisMove += int(structures.size());
        std::vector<Cell> bucketCells;
        std::vector<int> dynamiteColors;
        bool specialTriggered[N][N]{};

        // Inspect every structure before removing anything, so overlapping
        // structures still see their original balls and shared specials trigger once.
        for (const DissolvedStructure& s : structures) {
            combo_ += 1;
            totalBalls += int(s.cells.size());
            longestRow_ = std::max(longestRow_, int(s.cells.size()));
            rowLengthHist_[std::clamp(int(s.cells.size()), 0, N)] += 1;
            sumBase += baseScore(int(s.cells.size()), s.diagonal) * s.maxMultiplier;

            bool hasDynamite = false;
            for (const Cell& c : s.cells) {
                const Piece& p = board_[c.y][c.x];
                if (p.kind == PieceKind::Dynamite) {
                    hasDynamite = true;
                } else if (!specialTriggered[c.y][c.x]) {
                    if (p.kind == PieceKind::PaintBucket) {
                        specialTriggered[c.y][c.x] = true;
                        bucketCells.push_back(c);
                    } else if (p.kind == PieceKind::Hourglass) {
                        specialTriggered[c.y][c.x] = true;
                        timeLeft_ += 15;
                        events_.push_back(Event::Hourglass);
                    }
                }
            }
            if (hasDynamite) dynamiteColors.push_back(getMostFrequentColor(s.cells));
        }

        // Original SearchAndDissolveRow (0x0051731c @ 0x517a31) sets row balls to
        // shrink dissolve (state 2) BEFORE TDynamiteBarJoker::Dissolve (0x00419720)
        // calls ExplodeColor (0x005181d8 @ 0x5182c5, which checks ball->state == 0).
        // Therefore row balls keep shrink dissolving while other matching board balls explode.
        auto matchesDynamiteColor = [](const Piece& p, int color) {
            return (p.kind == PieceKind::Regular && p.color == color) ||
                   (p.kind == PieceKind::TwoColor &&
                    (p.color == color || p.color2 == color));
        };

        for (const DissolvedStructure& s : structures) {
            for (const Cell& c : s.cells) {
                Piece p = board_[c.y][c.x];
                if (p.empty()) continue;
                board_[c.y][c.x] = Piece{};
                dissolves_.push_back({c.x, c.y, p, 0});
            }
        }

        if (!dynamiteColors.empty()) {
            anyExploded = true;
            for (int color : dynamiteColors) {
                for (int y = 0; y < N; ++y) {
                    for (int x = 0; x < N; ++x) {
                        if (!board_[y][x].empty() && matchesDynamiteColor(board_[y][x], color)) {
                            board_[y][x] = Piece{};
                            addExplosion(x, y);
                        }
                    }
                }
            }
        }

        for (const Cell& b : bucketCells) paintBucketSetState(b);
        if (!bucketCells.empty()) events_.push_back(Event::PaintBucket);

        // A bucket repaint can complete new rows in the same pass.
        structures = collectDissolvedStructures();
    }

    if (any) {
        // ResolveDissolveAndScore (0x004a2a7c) checks HasDynamite (0x004c3570)
        // and plays explode.ogg or plop_away.ogg once per resolve, never both.
        if (anyExploded) events_.push_back(Event::Explosion);
        else events_.push_back(Event::Clear);

        comboClearedThisMove_ = true;
        const int gained = combo_ * sumBase;
        score_ += gained;
        totalRows_ += rowsThisMove;
        totalBalls_ += totalBalls;
        longestRow_ = std::max(longestRow_, totalBalls > 0 ? longestRow_ : 0);
        bestCombo_ = std::max(bestCombo_, combo_);
        moveScoreAccum_ += gained;
        highestMoveScore_ = std::max(highestMoveScore_, moveScoreAccum_);
        const int activeCombo = std::max(1, combo_);
        const int basePoints = combo_ > 1 ? gained / combo_ : gained;
        scorePopups_.push_back({lastMoveToX_ >= 0 ? lastMoveToX_ : 4,
                                lastMoveToY_ >= 0 ? lastMoveToY_ : 4,
                                gained, 0, basePoints, activeCombo});
        if (level_.timeBased) {
            timeLeft_ += rowTimeBonus(totalBalls);
            if (combo_ > 1) timeLeft_ += comboTimeBonus(combo_);
        }
        if (combo_ > 1) events_.push_back(Event::Combo);
    }
    return any;
}

// Original: TFivepStatistics::EndMove (0x004c0340).
void Game::endMoveStatistics() {
    if (!comboClearedThisMove_) {
        if (combo_ > 1) {
            comboHist_[std::clamp(combo_, 0, 32)] += 1;
        }
        combo_ = 0;
    }
    comboClearedThisMove_ = false;
}

bool Game::move(int fx, int fy, int tx, int ty) {
    const std::vector<Cell> path = findPath(fx, fy, tx, ty);
    if (gameOver_ || isBusy() || moveAnim_.active || path.size() < 2) {
        events_.push_back(Event::Invalid);
        return false;
    }

    if (level_.startUndo > 0 && undoLeft_ > 0) {
        UndoState s;
        std::copy(&board_[0][0], &board_[0][0] + N * N, &s.board[0][0]);
        s.score = score_;
        s.combo = combo_;
        s.moves = moves_;
        s.timeLeft = timeLeft_;
        s.undoLeft = undoLeft_;
        s.currentNewBalls = currentNewBalls_;
        s.nextNewBalls = nextNewBalls_;
        s.stepsBallInc = stepsBallInc_;
        s.nextStepsBallInc = nextStepsBallInc_;
        s.totalRows = totalRows_;
        s.totalBalls = totalBalls_;
        s.longestRow = longestRow_;
        s.bestCombo = bestCombo_;
        s.highestMoveScore = highestMoveScore_;
        s.rowLengthHist = rowLengthHist_;
        s.comboHist = comboHist_;
        s.preview = preview_;
        s.rng = rng_;
        s.timeAccum = timeAccum_;
        s.gameOver = gameOver_;
        s.comboClearedThisMove = comboClearedThisMove_;
        // Keep a bounded undo depth consistent with save/load limits.
        const size_t maxUndo = std::min<size_t>(size_t(level_.startUndo), 256);
        while (undoStack_.size() >= maxUndo) undoStack_.pop_front();
        undoStack_.push_back(std::move(s));
    }

    comboClearedThisMove_ = false;
    didClearThisMove_ = false;
    moveScoreAccum_ = 0;
    spawnRefillGuards_ = 0;
    propellerCursor_ = 0;
    pendingPropellers_.clear();
    propellersActedInPass_ = false;

    Piece p = board_[fy][fx];
    board_[fy][fx] = Piece{};
    board_[ty][tx] = p;
    moveAnim_ = MoveAnim{};
    moveAnim_.active = true;
    moveAnim_.t = 0;
    // Measured from the live 1.81 oracle: a six-cell path takes about 0.6 s,
    // i.e. ~0.10 s per cell.  The old 0.065 s/cell was roughly 1.5x too fast.
    moveAnim_.duration = std::max(0.12f, 0.10f * float(path.size() - 1));
    moveAnim_.fx = fx;
    moveAnim_.fy = fy;
    moveAnim_.tx = tx;
    moveAnim_.ty = ty;
    lastMoveToX_ = tx;
    lastMoveToY_ = ty;
    moveAnim_.piece = p;
    moveAnim_.path = path;
    moves_ += 1;
    events_.push_back(Event::Move);
    pendingMove_ = true;
    return true;
}

void Game::finishMove() {
    if (!pendingMove_ || gameOver_) return;
    pendingMove_ = false;
    turnPhase_ = TurnPhase::PostMoveDissolve;
    stepTurn();
}

void Game::collectPendingPropellers() {
    pendingPropellers_.clear();
    propellerCursor_ = 0;
    propellersActedInPass_ = false;
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const PieceKind k = board_[y][x].kind;
            if (k == PieceKind::Propeller || k == PieceKind::Magnet) {
                pendingPropellers_.push_back(Cell{x, y});
            }
        }
    }
}

// Original: TFivepGame::ProcessPropellers (0x004a3b24) &
// TAbstractBoard::GetNextBallHandle (0x00518464).
bool Game::stepNextPropeller(bool postSpawn) {
    while (propellerCursor_ < int(pendingPropellers_.size())) {
        const Cell pos = pendingPropellers_[size_t(propellerCursor_)];
        if (pos.x >= 0 && pos.x < N && pos.y >= 0 && pos.y < N) {
            const PieceKind k = board_[pos.y][pos.x].kind;
            const bool acted = (k == PieceKind::Propeller && propellerProcessAction(pos)) ||
                               (k == PieceKind::Magnet && magnetProcessAction(pos));
            if (acted) {
                propellersActedInPass_ = true;
                turnPhase_ = postSpawn ? TurnPhase::PostSpawnPropellerAnim
                                       : TurnPhase::PostMovePropellerAnim;
                return true;
            }
        }
        ++propellerCursor_;
    }
    return false;
}

// Original: TFivepGame::StepTurnState (0x0049d948).
void Game::stepTurn() {
    while (turnPhase_ != TurnPhase::Idle && !gameOver_) {
        switch (turnPhase_) {
            case TurnPhase::Idle:
                return;

            case TurnPhase::PostMoveDissolve:
                if (searchAndDissolveRows()) {
                    didClearThisMove_ = true;
                }
                collectPendingPropellers();
                turnPhase_ = TurnPhase::PostMovePropellers;
                break;

            case TurnPhase::PostMovePropellers:
                if (stepNextPropeller(false)) {
                    return;
                }
                if (propellersActedInPass_) {
                    propellersActedInPass_ = false;
                    if (searchAndDissolveRows()) {
                        didClearThisMove_ = true;
                    }
                }
                advanceSchedule();
                // EndMove runs before post-spawn dissolution (0x0049d948 Case 7) so a
                // non-clearing move resets any prior streak before random spawn clears.
                endMoveStatistics();
                if (!didClearThisMove_ || emptyCellCount() == N * N) {
                    turnPhase_ = TurnPhase::Spawning;
                } else {
                    turnPhase_ = TurnPhase::Idle;
                    return;
                }
                break;

            case TurnPhase::PostMovePropellerAnim:
                if (!propellerPushes_.empty()) return;
                turnPhase_ = TurnPhase::PostMovePropellers;
                break;

            case TurnPhase::Spawning:
                spawnWave();
                turnPhase_ = TurnPhase::PostSpawnDissolve;
                break;

            case TurnPhase::PostSpawnDissolve:
                searchAndDissolveRows();
                collectPendingPropellers();
                turnPhase_ = TurnPhase::PostSpawnPropellers;
                break;

            case TurnPhase::PostSpawnPropellers:
                if (stepNextPropeller(true)) {
                    return;
                }
                if (propellersActedInPass_) {
                    propellersActedInPass_ = false;
                    searchAndDissolveRows();
                }
                if (emptyCellCount() == N * N && spawnRefillGuards_ < 8 &&
                    (!preview_.empty() || nextNewBalls_ > 0)) {
                    ++spawnRefillGuards_;
                    if (preview_.empty()) {
                        fillPreview(std::max(1, refillCount(nextNewBalls_, N * N)));
                    }
                    turnPhase_ = TurnPhase::Spawning;
                    break;
                }
                if (boardFull()) {
                    gameOver_ = true;
                    events_.push_back(Event::GameOver);
                }
                turnPhase_ = TurnPhase::Idle;
                return;

            case TurnPhase::PostSpawnPropellerAnim:
                if (!propellerPushes_.empty()) return;
                turnPhase_ = TurnPhase::PostSpawnPropellers;
                break;
        }
    }
}

bool Game::undo() {
    if (gameOver_ || isBusy() || moveAnim_.active ||
        undoStack_.empty() || undoLeft_ <= 0) {
        return false;
    }
    UndoState s = std::move(undoStack_.back());
    undoStack_.pop_back();
    std::copy(&s.board[0][0], &s.board[0][0] + N * N, &board_[0][0]);
    score_ = s.score;
    combo_ = s.combo;
    moves_ = s.moves;
    timeLeft_ = s.timeLeft;
    undoLeft_ = std::max(0, s.undoLeft - 1);
    currentNewBalls_ = s.currentNewBalls;
    nextNewBalls_ = s.nextNewBalls;
    stepsBallInc_ = s.stepsBallInc;
    nextStepsBallInc_ = s.nextStepsBallInc;
    totalRows_ = s.totalRows;
    totalBalls_ = s.totalBalls;
    longestRow_ = s.longestRow;
    bestCombo_ = s.bestCombo;
    highestMoveScore_ = s.highestMoveScore;
    rowLengthHist_ = s.rowLengthHist;
    comboHist_ = s.comboHist;
    preview_ = std::move(s.preview);
    rng_ = s.rng;
    timeAccum_ = s.timeAccum;
    gameOver_ = s.gameOver;
    comboClearedThisMove_ = s.comboClearedThisMove;
    explosions_.clear();
    dissolves_.clear();
    scorePopups_.clear();
    propellerPushes_.clear();
    spawnAnims_.clear();
    moveAnim_ = MoveAnim{};
    pendingMove_ = false;
    turnPhase_ = TurnPhase::Idle;
    propellerCursor_ = 0;
    pendingPropellers_.clear();
    propellersActedInPass_ = false;
    moveScoreAccum_ = 0;
    spawnRefillGuards_ = 0;
    didClearThisMove_ = false;
    events_.clear();
    queuedSpecials_.clear();
    lastMoveToX_ = lastMoveToY_ = -1;
    return true;
}

bool Game::boardFull() const {
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            if (board_[y][x].empty()) return false;
    return true;
}

// Original: TFivepGame::OnTimerTick (0x004a1238).
void Game::tick(float dt) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    updateAnimations(dt);
    if (gameOver_) return;
    if (level_.timeBased) {
        timeAccum_ += std::min(dt, 10.0f);
        while (timeAccum_ >= 1.0f) {
            timeAccum_ -= 1.0f;
            if (timeLeft_ > 0) {
                --timeLeft_;
                if (timeLeft_ > 0 && timeLeft_ < 11) {
                    events_.push_back(Event::TimeoutWarning);
                }
            }
            if (timeLeft_ <= 0) {
                timeLeft_ = 0;
                if (combo_ > 1) {
                    comboHist_[std::clamp(combo_, 0, 32)] += 1;
                    combo_ = 0;
                }
                moveAnim_.active = false;
                pendingMove_ = false;
                turnPhase_ = TurnPhase::Idle;
                pendingPropellers_.clear();
                propellersActedInPass_ = false;
                gameOver_ = true;
                events_.push_back(Event::GameOver);
                break;
            }
        }
    }
}

void Game::updateAnimations(float dt) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    float remaining = std::min(dt, 10.0f);
    while (remaining > 0.0f) {
        const float step = std::min(remaining, 0.05f);
        remaining -= step;

        for (auto& e : explosions_) e.t += step;
        explosions_.erase(std::remove_if(explosions_.begin(), explosions_.end(),
                                         [](const Explosion& e) { return e.t >= 0.64f; }),
                          explosions_.end());
        for (auto& d : dissolves_) d.t += step;
        // Oracle capture: a dissolving ball shrinks over 22 frames at 30 fps
        // (0.73 s), the same 16-step/45.6 ms clock as the plop.
        dissolves_.erase(std::remove_if(dissolves_.begin(), dissolves_.end(),
                                        [](const Dissolve& d) { return d.t >= 0.73f; }),
                         dissolves_.end());
        for (auto& p : scorePopups_) p.t += step;
        // ResolveDissolveAndScore (0x004a2a7c) spawns floating combofont text with
        // TMyFloat(2, 5, 3) (~2.005 s) upward float while glitzern2 sparkles for ~1.10 s.
        scorePopups_.erase(std::remove_if(scorePopups_.begin(), scorePopups_.end(),
                                          [](const ScorePopup& p) { return p.t >= 2.005f; }),
                           scorePopups_.end());
        for (auto& b : propellerPushes_) b.t += step;
        propellerPushes_.erase(std::remove_if(propellerPushes_.begin(), propellerPushes_.end(),
                                       [](const PropellerPush& b) { return b.t >= b.duration; }),
                        propellerPushes_.end());
        for (auto& s : spawnAnims_) s.t += step;
        spawnAnims_.erase(std::remove_if(spawnAnims_.begin(), spawnAnims_.end(),
                                         [](const SpawnAnim& s) { return s.t >= 0.73f; }),
                          spawnAnims_.end());

        if (!gameOver_) {
            if (moveAnim_.active) {
                moveAnim_.t += step;
                if (moveAnim_.t >= moveAnim_.duration) {
                    moveAnim_.active = false;
                    finishMove();
                }
            } else if ((turnPhase_ == TurnPhase::PostMovePropellerAnim ||
                        turnPhase_ == TurnPhase::PostSpawnPropellerAnim) &&
                       propellerPushes_.empty()) {
                stepTurn();
            }
        }
    }
}

std::vector<Game::Event> Game::takeEvents() {
    std::vector<Event> out = std::move(events_);
    events_.clear();
    return out;
}

std::vector<PieceKind> Game::drainQueuedSpecials() {
    std::vector<PieceKind> out = std::move(queuedSpecials_);
    queuedSpecials_.clear();
    return out;
}

bool Game::saveState(std::ostream& out) const {
    if (isBusy() || moveAnim_.active) return false;
    out << "ALGAME 6\n";
    out << score_ << ' ' << combo_ << ' ' << moves_ << ' ' << timeLeft_ << ' '
        << undoLeft_ << ' ' << (gameOver_ ? 1 : 0) << ' '
        << currentNewBalls_ << ' ' << nextNewBalls_ << ' '
        << stepsBallInc_ << ' ' << nextStepsBallInc_ << ' ' << seed_ << ' '
        << totalRows_ << ' ' << totalBalls_ << ' ' << longestRow_ << ' '
        << bestCombo_ << ' ' << highestMoveScore_ << '\n';

    out << "rowhist";
    for (int v : rowLengthHist_) out << ' ' << v;
    out << "\ncomboHist";
    for (int v : comboHist_) out << ' ' << v;
    out << '\n';

    out << "board\n";
    writeBoard(out, board_);

    out << "preview " << preview_.size() << '\n';
    for (const Piece& p : preview_) writePiece(out, p);

    out << "undo " << undoStack_.size() << '\n';
    for (const UndoState& u : undoStack_) {
        writeBoard(out, u.board);
        out << u.score << ' ' << u.combo << ' ' << u.moves << ' ' << u.timeLeft << ' '
            << u.undoLeft << ' ' << u.currentNewBalls << ' ' << u.nextNewBalls << ' '
            << u.stepsBallInc << ' ' << u.nextStepsBallInc << ' '
            << u.totalRows << ' ' << u.totalBalls << ' ' << u.longestRow << ' '
            << u.bestCombo << ' ' << u.highestMoveScore << '\n';
        out << "rowhist";
        for (int v : u.rowLengthHist) out << ' ' << v;
        out << "\ncomboHist";
        for (int v : u.comboHist) out << ' ' << v;
        out << '\n';
        out << "preview " << u.preview.size() << '\n';
        for (const Piece& p : u.preview) writePiece(out, p);
        writeRng(out, u.rng);
        out << "clock " << u.timeAccum << ' ' << (u.gameOver ? 1 : 0) << '\n';
        out << "comboCleared " << (u.comboClearedThisMove ? 1 : 0) << '\n';
    }
    writeRng(out, rng_);
    out << "clock " << timeAccum_ << ' ' << (gameOver_ ? 1 : 0) << '\n';
    out << "comboCleared " << (comboClearedThisMove_ ? 1 : 0) << '\n';
    return bool(out);
}

bool Game::loadState(std::istream& in) {
    Game tmp(*this);
    std::string magic;
    int version = 0;
    if (!(in >> magic >> version) || magic != "ALGAME" ||
        (version != 3 && version != 4 && version != 5 && version != 6)) {
        return false;
    }

    int gameOver = 0;
    if (!(in >> tmp.score_ >> tmp.combo_ >> tmp.moves_ >> tmp.timeLeft_ >> tmp.undoLeft_ >> gameOver
             >> tmp.currentNewBalls_ >> tmp.nextNewBalls_ >> tmp.stepsBallInc_
             >> tmp.nextStepsBallInc_ >> tmp.seed_
             >> tmp.totalRows_ >> tmp.totalBalls_ >> tmp.longestRow_
             >> tmp.bestCombo_ >> tmp.highestMoveScore_)) {
        return false;
    }
    tmp.score_ = std::max(0, tmp.score_);
    tmp.combo_ = std::max(0, tmp.combo_);
    tmp.moves_ = std::max(0, tmp.moves_);
    tmp.timeLeft_ = std::max(0, tmp.timeLeft_);
    tmp.undoLeft_ = std::max(0, tmp.undoLeft_);
    tmp.currentNewBalls_ = std::clamp(tmp.currentNewBalls_, 0, kPreviewSize);
    tmp.nextNewBalls_ = std::clamp(tmp.nextNewBalls_, 0, kPreviewSize);
    tmp.stepsBallInc_ = std::max(0, tmp.stepsBallInc_);
    tmp.nextStepsBallInc_ = std::max(0, tmp.nextStepsBallInc_);
    tmp.totalRows_ = std::max(0, tmp.totalRows_);
    tmp.totalBalls_ = std::max(0, tmp.totalBalls_);
    tmp.longestRow_ = std::max(0, tmp.longestRow_);
    tmp.bestCombo_ = std::max(0, tmp.bestCombo_);
    tmp.highestMoveScore_ = std::max(0, tmp.highestMoveScore_);
    tmp.gameOver_ = gameOver != 0;

    std::string label;
    if (version >= 4) {
        if (!(in >> label) || label != "rowhist") return false;
        for (int& v : tmp.rowLengthHist_) {
            if (!(in >> v)) return false;
            v = std::max(0, v);
        }
        if (!(in >> label) || label != "comboHist") return false;
        for (int& v : tmp.comboHist_) {
            if (!(in >> v)) return false;
            v = std::max(0, v);
        }
    } else {
        tmp.rowLengthHist_.fill(0);
        tmp.comboHist_.fill(0);
    }

    if (!(in >> label) || label != "board" || !readBoard(in, tmp.board_)) return false;

    size_t count = 0;
    if (!(in >> label >> count) || label != "preview" || count > 256) return false;
    tmp.preview_.clear();
    tmp.preview_.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        Piece p;
        if (!readPiece(in, p)) return false;
        tmp.preview_.push_back(p);
    }

    if (!(in >> label >> count) || label != "undo" || count > 256) return false;
    tmp.undoStack_.clear();
    for (size_t i = 0; i < count; ++i) {
        UndoState u;
        if (!readBoard(in, u.board)) return false;
        if (!(in >> u.score >> u.combo >> u.moves >> u.timeLeft >> u.undoLeft
                 >> u.currentNewBalls >> u.nextNewBalls >> u.stepsBallInc
                 >> u.nextStepsBallInc >> u.totalRows >> u.totalBalls
                 >> u.longestRow >> u.bestCombo >> u.highestMoveScore)) {
            return false;
        }
        u.score = std::max(0, u.score);
        u.combo = std::max(0, u.combo);
        u.moves = std::max(0, u.moves);
        u.timeLeft = std::max(0, u.timeLeft);
        u.undoLeft = std::max(0, u.undoLeft);
        u.currentNewBalls = std::clamp(u.currentNewBalls, 0, kPreviewSize);
        u.nextNewBalls = std::clamp(u.nextNewBalls, 0, kPreviewSize);
        u.stepsBallInc = std::max(0, u.stepsBallInc);
        u.nextStepsBallInc = std::max(0, u.nextStepsBallInc);
        u.totalRows = std::max(0, u.totalRows);
        u.totalBalls = std::max(0, u.totalBalls);
        u.longestRow = std::max(0, u.longestRow);
        u.bestCombo = std::max(0, u.bestCombo);
        u.highestMoveScore = std::max(0, u.highestMoveScore);
        if (version >= 4) {
            if (!(in >> label) || label != "rowhist") return false;
            for (int& v : u.rowLengthHist) {
                if (!(in >> v)) return false;
                v = std::max(0, v);
            }
            if (!(in >> label) || label != "comboHist") return false;
            for (int& v : u.comboHist) {
                if (!(in >> v)) return false;
                v = std::max(0, v);
            }
        }
        size_t previewCount = 0;
        if (!(in >> label >> previewCount) || label != "preview" || previewCount > 256) return false;
        u.preview.reserve(previewCount);
        for (size_t j = 0; j < previewCount; ++j) {
            Piece p;
            if (!readPiece(in, p)) return false;
            u.preview.push_back(p);
        }
        if (!readRng(in, version, u.rng)) return false;
        int undoGameOver = 0;
        if (!(in >> label >> u.timeAccum >> undoGameOver) || label != "clock" ||
            !std::isfinite(u.timeAccum)) {
            return false;
        }
        u.timeAccum = std::clamp(u.timeAccum, 0.0f, 0.9999f);
        u.gameOver = undoGameOver != 0;
        if (version >= 5) {
            int undoComboCleared = 0;
            if (!(in >> label >> undoComboCleared) || label != "comboCleared") return false;
            u.comboClearedThisMove = undoComboCleared != 0;
        } else {
            u.comboClearedThisMove = false;
        }
        tmp.undoStack_.push_back(std::move(u));
    }

    if (!readRng(in, version, tmp.rng_)) return false;
    int topGameOver = 0;
    if (!(in >> label >> tmp.timeAccum_ >> topGameOver) || label != "clock" ||
        !std::isfinite(tmp.timeAccum_)) {
        return false;
    }
    tmp.timeAccum_ = std::clamp(tmp.timeAccum_, 0.0f, 0.9999f);
    tmp.gameOver_ = topGameOver != 0;
    if (version >= 5) {
        int topComboCleared = 0;
        if (!(in >> label >> topComboCleared) || label != "comboCleared") return false;
        tmp.comboClearedThisMove_ = topComboCleared != 0;
    } else {
        tmp.comboClearedThisMove_ = false;
    }

    tmp.explosions_.clear();
    tmp.dissolves_.clear();
    tmp.scorePopups_.clear();
    tmp.propellerPushes_.clear();
    tmp.spawnAnims_.clear();
    tmp.events_.clear();
    tmp.moveAnim_ = MoveAnim{};
    tmp.pendingMove_ = false;
    tmp.turnPhase_ = TurnPhase::Idle;
    tmp.propellerCursor_ = 0;
    tmp.pendingPropellers_.clear();
    tmp.propellersActedInPass_ = false;
    tmp.moveScoreAccum_ = 0;
    tmp.spawnRefillGuards_ = 0;
    tmp.didClearThisMove_ = false;
    tmp.queuedSpecials_.clear();
    tmp.lastMoveToX_ = tmp.lastMoveToY_ = -1;
    *this = std::move(tmp);
    return true;
}
