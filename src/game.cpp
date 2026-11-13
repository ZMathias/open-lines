#include "game.h"

#include <algorithm>
#include <istream>
#include <ostream>
#include <queue>
#include <set>
#include <utility>

namespace {
constexpr int kPreviewSize = 9;   // MAX_NEXTBALLS

void writePiece(std::ostream& out, const Piece& p) {
    out << int(p.kind) << ' ' << p.color << ' ' << p.color2 << ' ' << p.mult << '\n';
}

bool readPiece(std::istream& in, Piece& p) {
    int kind = 0;
    if (!(in >> kind >> p.color >> p.color2 >> p.mult)) return false;
    p.kind = static_cast<PieceKind>(std::clamp(kind, 0, int(PieceKind::Magnet)));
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
    std::random_device rd;
    seed_ = rd();
    rng_.seed(seed_);
    for (auto& row : board_) for (auto& p : row) p = Piece{};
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
    rng_.seed(seed_);

    for (auto& row : board_) for (auto& p : row) p = Piece{};

    score_ = 0;
    combo_ = 0;
    moves_ = 0;
    undoLeft_ = level_.startUndo;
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
    fanBlows_.clear();
    spawnAnims_.clear();
    lastMoveToX_ = lastMoveToY_ = -1;
    events_.clear();
    moveAnim_ = MoveAnim{};
    pendingMove_ = false;

    placeStartBalls();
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
    if (stepsBallInc_ == 0) {
        stepsBallInc_ += nextStepsBallInc_;
        nextNewBalls_ = currentNewBalls_ + 1;
        nextStepsBallInc_ -= 1;
        if (stepsBallInc_ == 0) {
            nextStepsBallInc_ = level_.increaseNMoves;
            stepsBallInc_ = level_.increaseNMoves;
            currentNewBalls_ += 1;
        }
    } else {
        stepsBallInc_ -= 1;
        nextNewBalls_ = currentNewBalls_;
    }
}

Piece Game::spawnPiece() {
    // Exact TFivepLevel::InitializeBallFactory weights.
    //
    //   regular colours : 2000 / regularColors each (total 2000)
    //   joker           : jokerProb * 10
    //   two-colour      : twoColorProb * 10 per variant (3 variants)
    //   multiplicator   : (multiplicatorProb * 10) / 3 per variant
    //   bucket/dynamite/propeller/hourglass : prob * 10
    //
    // The magnet class exists in the binary but is never added to the factory.
    struct Entry { Piece p; int weight; };
    std::vector<Entry> table;

    const int colours = std::max(1, level_.regularColors);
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

    add(PieceKind::Joker, level_.jokerProb * 10);

    // Colour order in the original: 0 black, 1 blue, 2 red, 3 white,
    // 4 yellow, 5 green, 6 orange, 7 lblue, 8 purple.
    static const int pairs[3][2] = {{1, 3}, {2, 6}, {5, 4}}; // blue/white, red/orange, green/yellow
    for (const auto& pair : pairs) {
        add(PieceKind::TwoColor, level_.twoColorProb * 10, pair[0], pair[1]);
    }

    const int multWeight = (level_.multiplicatorProb * 10) / 3;
    add(PieceKind::Multiplier, multWeight, -1, -1, 3);
    add(PieceKind::Multiplier, multWeight, -1, -1, 6);
    add(PieceKind::Multiplier, multWeight, -1, -1, 9);

    add(PieceKind::Bucket, level_.bucketProb * 10);
    add(PieceKind::Dynamite, level_.dynamiteProb * 10);
    add(PieceKind::Fan, level_.propellerProb * 10);
    add(PieceKind::Hourglass, level_.hourglassProb * 10);

    int total = 0;
    for (const auto& e : table) total += e.weight;
    if (total <= 0) {
        Piece p; p.kind = PieceKind::Regular; p.color = 0;
        return p;
    }

    std::uniform_int_distribution<int> dist(1, total);
    int roll = dist(rng_);
    for (const auto& e : table) {
        roll -= e.weight;
        if (roll <= 0) return e.p;
    }
    return table.front().p;
}

void Game::fillPreview(int count) {
    for (int i = 0; i < count; ++i) preview_.push_back(spawnPiece());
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
    const Cell c = free[rng_() % free.size()];
    board_[c.y][c.x] = p;
    spawnAnims_.push_back({c.x, c.y, 0});
}

void Game::placeStartBalls() {
    // StartNewGame generates startballs pieces and injects them directly;
    // they are not taken from the preview queue.
    if (level_.startBalls <= 0) return;
    for (int i = 0; i < level_.startBalls; ++i) {
        placeOnRandomEmpty(spawnPiece());
    }
    // The original plays plop once per injection batch, not once per ball
    // (FUN_004aa360, the TBallFactory inject path).
    events_.push_back(Event::Spawn);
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
        const Cell c = free[rng_() % free.size()];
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

std::vector<Cell> Game::findPath(int fx, int fy, int tx, int ty) const {
    if (fx < 0 || fy < 0 || tx < 0 || ty < 0 || fx >= N || fy >= N || tx >= N || ty >= N) return {};
    if (fx == tx && fy == ty) return {};
    const Piece& source = board_[fy][fx];
    if (source.empty() || !source.movable()) return {};
    if (!board_[ty][tx].empty()) return {};

    // The original game floods the connected empty fields and reconstructs the
    // shortest path. 4-connected, no diagonals.
    static const int dx[4] = {0, 1, 0, -1}; // N, E, S, W
    static const int dy[4] = {-1, 0, 1, 0};

    bool seen[N][N] = {};
    int prevX[N][N] = {};
    int prevY[N][N] = {};
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) { prevX[y][x] = -1; prevY[y][x] = -1; }

    std::queue<Cell> queue;
    seen[fy][fx] = true;
    prevX[fy][fx] = fx;
    prevY[fy][fx] = fy;
    queue.push({fx, fy});

    while (!queue.empty()) {
        const Cell c = queue.front();
        queue.pop();
        if (c.x == tx && c.y == ty) break;
        for (int d = 0; d < 4; ++d) {
            const int nx = c.x + dx[d];
            const int ny = c.y + dy[d];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            if (seen[ny][nx]) continue;
            if (!board_[ny][nx].empty()) continue;
            seen[ny][nx] = true;
            prevX[ny][nx] = c.x;
            prevY[ny][nx] = c.y;
            queue.push({nx, ny});
        }
    }

    if (!seen[ty][tx]) return {};

    std::vector<Cell> path;
    int x = tx, y = ty;
    while (x != fx || y != fy) {
        path.push_back({x, y});
        const int px = prevX[y][x];
        const int py = prevY[y][x];
        if (px < 0 || py < 0) return {};
        x = px;
        y = py;
    }
    path.push_back({fx, fy});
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
    bool seen[N][N] = {};
    std::queue<Cell> queue;
    seen[fy][fx] = true;
    queue.push({fx, fy});

    while (!queue.empty()) {
        const Cell c = queue.front();
        queue.pop();
        for (int d = 0; d < 4; ++d) {
            const int nx = c.x + dx[d];
            const int ny = c.y + dy[d];
            if (nx < 0 || ny < 0 || nx >= N || ny >= N) continue;
            if (seen[ny][nx] || !board_[ny][nx].empty()) continue;
            seen[ny][nx] = true;
            result.push_back({nx, ny});
            queue.push({nx, ny});
        }
    }
    return result;
}

bool Game::canMove(int fx, int fy, int tx, int ty) const {
    return findPath(fx, fy, tx, ty).size() >= 2;
}

std::vector<Match> Game::findMatches() const {
    // The original walks each of the four axes and builds maximal runs of
    // mutually compatible balls. A run is compatible while there is at least
    // one base colour that every ball in the run can take:
    //   - a regular ball forces that colour,
    //   - a two-colour ball restricts the run to its two colours,
    //   - every special (joker, dynamite, bucket, multiplier, propeller,
    //     hourglass) is a wildcard and does not restrict the run.
    // A run is only valid if it also contains at least one regular ball,
    // because the original stores the row colour only from base-colour balls.
    std::vector<Match> matches;

    static const int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (const auto& dir : dirs) {
        const int dx = dir[0], dy = dir[1];
        for (int sy = 0; sy < N; ++sy) {
            for (int sx = 0; sx < N; ++sx) {
                const int px = sx - dx, py = sy - dy;
                if (px >= 0 && px < N && py >= 0 && py < N) continue; // not a line start

                std::vector<Cell> run;
                bool candidates[9] = {true, true, true, true, true, true, true, true, true};
                int baseColor = -1;
                bool hasBase = false;

                auto closeRun = [&]() {
                    if (int(run.size()) >= level_.minimumRowSize && hasBase) {
                        Match m;
                        m.cells = run;
                        m.color = baseColor;
                        m.diagonal = (dx != 0 && dy != 0);
                        for (const Cell& c : run) {
                            const Piece& p = board_[c.y][c.x];
                            if (p.kind == PieceKind::Multiplier)
                                m.maxMultiplier = std::max(m.maxMultiplier, p.mult);
                        }
                        matches.push_back(std::move(m));
                    }
                    run.clear();
                    for (bool& b : candidates) b = true;
                    baseColor = -1;
                    hasBase = false;
                };

                auto addBall = [&](const Cell& c, const Piece& p) {
                    bool next[9];
                    for (int i = 0; i < 9; ++i) next[i] = candidates[i];
                    if (p.kind == PieceKind::Regular) {
                        for (int i = 0; i < 9; ++i) next[i] = next[i] && (i == p.color);
                        if (!hasBase) { hasBase = true; baseColor = p.color; }
                    } else if (p.kind == PieceKind::TwoColor) {
                        for (int i = 0; i < 9; ++i)
                            next[i] = next[i] && (i == p.color || i == p.color2);
                    }
                    bool any = false;
                    for (bool b : next) any = any || b;
                    if (!any) return false;
                    for (int i = 0; i < 9; ++i) candidates[i] = next[i];
                    run.push_back(c);
                    return true;
                };

                int cx = sx, cy = sy;
                while (cx >= 0 && cx < N && cy >= 0 && cy < N) {
                    const Cell c{cx, cy};
                    const Piece& p = board_[cy][cx];
                    if (p.empty()) {
                        closeRun();
                    } else if (!addBall(c, p)) {
                        closeRun();
                        addBall(c, p);
                    }
                    cx += dx;
                    cy += dy;
                }
                closeRun();
            }
        }
    }

    return matches;
}

int Game::baseScore(int length, bool diagonal) {
    const int idx = length + (diagonal ? 1 : 0);
    static const int table[] = {0, 0, 0, 0, 0, 3, 5, 8, 12, 17, 23, 30, 38, 47, 57, 68, 80};
    if (idx < 5) return 0;
    if (idx <= 16) return table[idx];
    return table[16] + (idx - 16) * 13;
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

int Game::mostFrequentColor(const std::vector<Cell>& cells) const {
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

int Game::randomBucketColor() {
    // TFivepLevel::RandomBallColor: random() % (regularColors - 1).
    const int n = std::max(1, level_.regularColors);
    if (n <= 1) return 0;
    std::uniform_int_distribution<int> d(0, n - 2);
    return d(rng_);
}

void Game::applyBucket(const Cell& b) {
    // TPaintBucketJoker::SetState with an initial recursion depth of 1
    // repaints the whole 5x5 square around the bucket. Only coloured balls
    // are affected; jokers and other specials keep their identity.
    const int newColor = randomBucketColor();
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
                p.color = newColor; // second colour is unchanged in the original
            }
        }
    }
}

void Game::applyFan(const Cell& f) {
    // TPropellerJoker::Dissolve scans N,S,NE,SW,E,W,SE,NW. For the first
    // direction where the first ball has empty space beyond it, the ball is
    // blown to the farthest empty cell in that direction.
    static const int dx[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    static const int dy[8] = {-1, 1, -1, 1, 0, 0, 1, -1};
    for (int d = 0; d < 8; ++d) {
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
        const int dist = std::max(std::abs(lastX - ballX), std::abs(lastY - ballY));
        fanBlows_.push_back({ballX, ballY, lastX, lastY, p, 0,
                             std::max(0.12f, 0.06f * float(dist))});
        return; // the original returns after the first successful blow
    }
}

bool Game::resolveMatches() {
    int totalBalls = 0;
    int sumBase = 0;
    bool any = false;

    std::vector<Match> matches = findMatches();
    while (!matches.empty()) {
        any = true;
        std::vector<Cell> bucketCells;
        std::vector<Cell> fanCells;
        std::vector<int> dynamiteColors;

        // Inspect every structure before removing anything, so overlapping
        // matches still see their original balls.
        for (const Match& m : matches) {
            combo_ += 1;
            totalBalls += int(m.cells.size());
            sumBase += baseScore(int(m.cells.size()), m.diagonal) * m.maxMultiplier;

            bool hasDynamite = false;
            for (const Cell& c : m.cells) {
                const Piece& p = board_[c.y][c.x];
                if (p.kind == PieceKind::Bucket) bucketCells.push_back(c);
                else if (p.kind == PieceKind::Fan) fanCells.push_back(c);
                else if (p.kind == PieceKind::Dynamite) hasDynamite = true;
                else if (p.kind == PieceKind::Hourglass) {
                    timeLeft_ += 15;
                    events_.push_back(Event::Hourglass);
                }
            }
            if (hasDynamite) dynamiteColors.push_back(mostFrequentColor(m.cells));
        }

        for (const Match& m : matches) {
            for (const Cell& c : m.cells) {
                Piece p = board_[c.y][c.x];
                board_[c.y][c.x] = Piece{};
                // Normal clears shrink and sparkle; only dynamite uses the
                // 14-frame fireball explosion (verified against the oracle).
                dissolves_.push_back({c.x, c.y, p, 0});
            }
            // TDissolvedStructure plays plop_away (or explode) once per
            // dissolved structure, not once per ball or per resolve pass.
            events_.push_back(Event::Clear);
        }

        // Dynamite removes every remaining ball of the chosen colour(s).
        for (int color : dynamiteColors) {
            bool exploded = false;
            for (int y = 0; y < N; ++y) {
                for (int x = 0; x < N; ++x) {
                    const Piece& p = board_[y][x];
                    if (p.empty()) continue;
                    if ((p.kind == PieceKind::Regular && p.color == color) ||
                        (p.kind == PieceKind::TwoColor &&
                         (p.color == color || p.color2 == color))) {
                        board_[y][x] = Piece{};
                        addExplosion(x, y);
                        exploded = true;
                    }
                }
            }
            if (exploded) events_.push_back(Event::Explosion);
        }

        for (const Cell& b : bucketCells) applyBucket(b);
        if (!bucketCells.empty()) events_.push_back(Event::Bucket);

        for (const Cell& f : fanCells) applyFan(f);
        if (!fanCells.empty()) events_.push_back(Event::Fan);

        // A bucket repaint or fan push can complete new rows in the same move.
        matches = findMatches();
    }

    if (any) {
        const int gained = combo_ * sumBase;
        score_ += gained;
        scorePopups_.push_back({lastMoveToX_ >= 0 ? lastMoveToX_ : 4,
                                lastMoveToY_ >= 0 ? lastMoveToY_ : 4,
                                gained, 0});
        if (level_.timeBased) {
            timeLeft_ += rowTimeBonus(totalBalls);
            if (combo_ > 1) timeLeft_ += comboTimeBonus(combo_);
        }
        if (combo_ > 1) events_.push_back(Event::Combo);
    } else {
        combo_ = 0;
    }
    return any;
}

bool Game::move(int fx, int fy, int tx, int ty) {
    const std::vector<Cell> path = findPath(fx, fy, tx, ty);
    if (gameOver_ || pendingMove_ || moveAnim_.active || path.size() < 2) {
        events_.push_back(Event::Invalid);
        return false;
    }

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
    s.preview = preview_;
    s.rng = rng_;
    s.timeAccum = timeAccum_;
    s.gameOver = gameOver_;
    // The original only offers startundo undos, so there is no reason to keep
    // an unbounded history. Drop the oldest snapshot once the ring is full.
    const size_t maxUndo = size_t(std::max(1, level_.startUndo));
    while (undoStack_.size() >= maxUndo) undoStack_.pop_front();
    undoStack_.push_back(std::move(s));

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
    if (!pendingMove_) return;
    pendingMove_ = false;

    // The schedule advances on every completed move, including clears
    // (0x49e0f7 and 0x49e195 in the original).
    const bool cleared = resolveMatches();
    advanceSchedule();

    if (!cleared) {
        spawnAndRefill();
        if (boardFull()) {
            gameOver_ = true;
            events_.push_back(Event::GameOver);
        }
        return;
    }

    // A clear normally injects nothing, but an empty board is refilled through
    // the same queue path (FUN_004aa158 state 0 -> FUN_004aa360).
    if (emptyCellCount() == N * N) {
        spawnAndRefill();
    }
}

bool Game::undo() {
    if (undoStack_.empty() || undoLeft_ <= 0) return false;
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
    preview_ = std::move(s.preview);
    rng_ = s.rng;
    timeAccum_ = s.timeAccum;
    gameOver_ = s.gameOver;
    explosions_.clear();
    dissolves_.clear();
    scorePopups_.clear();
    fanBlows_.clear();
    spawnAnims_.clear();
    moveAnim_ = MoveAnim{};
    pendingMove_ = false;
    lastMoveToX_ = lastMoveToY_ = -1;
    return true;
}

bool Game::boardFull() const {
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            if (board_[y][x].empty()) return false;
    return true;
}

void Game::tick(float dt) {
    updateAnimations(dt);
    if (gameOver_) return;
    if (level_.timeBased) {
        timeAccum_ += dt;
        while (timeAccum_ >= 1.0f) {
            timeAccum_ -= 1.0f;
            if (timeLeft_ > 0) --timeLeft_;
            if (timeLeft_ <= 0) {
                timeLeft_ = 0;
                gameOver_ = true;
                events_.push_back(Event::GameOver);
                break;
            }
        }
    }
}

void Game::updateAnimations(float dt) {
    if (moveAnim_.active) {
        moveAnim_.t += dt;
        if (moveAnim_.t >= moveAnim_.duration) {
            moveAnim_.active = false;
            finishMove();
        }
    }
    for (auto& e : explosions_) e.t += dt;
    explosions_.erase(std::remove_if(explosions_.begin(), explosions_.end(),
                                     [](const Explosion& e) { return e.t >= 0.64f; }),
                      explosions_.end());
    for (auto& d : dissolves_) d.t += dt;
    dissolves_.erase(std::remove_if(dissolves_.begin(), dissolves_.end(),
                                    [](const Dissolve& d) { return d.t >= 0.65f; }),
                     dissolves_.end());
    for (auto& p : scorePopups_) p.t += dt;
    scorePopups_.erase(std::remove_if(scorePopups_.begin(), scorePopups_.end(),
                                      [](const ScorePopup& p) { return p.t >= 0.80f; }),
                       scorePopups_.end());
    for (auto& b : fanBlows_) b.t += dt;
    fanBlows_.erase(std::remove_if(fanBlows_.begin(), fanBlows_.end(),
                                   [](const FanBlow& b) { return b.t >= b.duration; }),
                    fanBlows_.end());
    for (auto& s : spawnAnims_) s.t += dt;
    spawnAnims_.erase(std::remove_if(spawnAnims_.begin(), spawnAnims_.end(),
                                     [](const SpawnAnim& s) { return s.t >= 0.73f; }),
                      spawnAnims_.end());
}

std::vector<Game::Event> Game::takeEvents() {
    std::vector<Event> out = std::move(events_);
    events_.clear();
    return out;
}

bool Game::saveState(std::ostream& out) const {
    out << "ALGAME 1\n";
    out << score_ << ' ' << combo_ << ' ' << moves_ << ' ' << timeLeft_ << ' '
        << undoLeft_ << ' ' << (gameOver_ ? 1 : 0) << ' '
        << currentNewBalls_ << ' ' << nextNewBalls_ << ' '
        << stepsBallInc_ << ' ' << nextStepsBallInc_ << ' ' << seed_ << '\n';

    out << "board\n";
    writeBoard(out, board_);

    out << "preview " << preview_.size() << '\n';
    for (const Piece& p : preview_) writePiece(out, p);

    out << "undo " << undoStack_.size() << '\n';
    for (const UndoState& u : undoStack_) {
        writeBoard(out, u.board);
        out << u.score << ' ' << u.combo << ' ' << u.moves << ' ' << u.timeLeft << ' '
            << u.undoLeft << ' ' << u.currentNewBalls << ' ' << u.nextNewBalls << ' '
            << u.stepsBallInc << ' ' << u.nextStepsBallInc << '\n';
        out << "preview " << u.preview.size() << '\n';
        for (const Piece& p : u.preview) writePiece(out, p);
        out << "rng " << u.rng << '\n';
        out << "clock " << u.timeAccum << ' ' << (u.gameOver ? 1 : 0) << '\n';
    }
    out << "rng " << rng_ << '\n';
    out << "clock " << timeAccum_ << ' ' << (gameOver_ ? 1 : 0) << '\n';
    return bool(out);
}

bool Game::loadState(std::istream& in) {
    std::string magic;
    int version = 0;
    if (!(in >> magic >> version) || magic != "ALGAME" || version != 1) return false;

    int gameOver = 0;
    if (!(in >> score_ >> combo_ >> moves_ >> timeLeft_ >> undoLeft_ >> gameOver
             >> currentNewBalls_ >> nextNewBalls_ >> stepsBallInc_
             >> nextStepsBallInc_ >> seed_)) {
        return false;
    }
    score_ = std::max(0, score_);
    combo_ = std::max(0, combo_);
    moves_ = std::max(0, moves_);
    timeLeft_ = std::max(0, timeLeft_);
    undoLeft_ = std::max(0, undoLeft_);
    currentNewBalls_ = std::clamp(currentNewBalls_, 0, kPreviewSize);
    nextNewBalls_ = std::clamp(nextNewBalls_, 0, kPreviewSize);
    stepsBallInc_ = std::max(0, stepsBallInc_);
    nextStepsBallInc_ = std::max(0, nextStepsBallInc_);
    gameOver_ = gameOver != 0;

    std::string label;
    if (!(in >> label) || label != "board" || !readBoard(in, board_)) return false;

    size_t count = 0;
    if (!(in >> label >> count) || label != "preview" || count > 64) return false;
    preview_.clear();
    preview_.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        Piece p;
        if (!readPiece(in, p)) return false;
        preview_.push_back(p);
    }

    if (!(in >> label >> count) || label != "undo" || count > 64) return false;
    undoStack_.clear();
    for (size_t i = 0; i < count; ++i) {
        UndoState u;
        if (!readBoard(in, u.board)) return false;
        if (!(in >> u.score >> u.combo >> u.moves >> u.timeLeft >> u.undoLeft
                 >> u.currentNewBalls >> u.nextNewBalls >> u.stepsBallInc
                 >> u.nextStepsBallInc)) {
            return false;
        }
        size_t previewCount = 0;
        if (!(in >> label >> previewCount) || label != "preview" || previewCount > 64) return false;
        u.preview.reserve(previewCount);
        for (size_t j = 0; j < previewCount; ++j) {
            Piece p;
            if (!readPiece(in, p)) return false;
            u.preview.push_back(p);
        }
        if (!(in >> label) || label != "rng" || !(in >> u.rng)) return false;
        int undoGameOver = 0;
        if (!(in >> label >> u.timeAccum >> undoGameOver) || label != "clock") return false;
        u.gameOver = undoGameOver != 0;
        undoStack_.push_back(std::move(u));
    }

    // The top-level RNG and clock are the final records.  The stream restores
    // the exact generator state, so a resumed game continues the same
    // sequence rather than merely reseeding from the saved seed.
    if (!(in >> label) || label != "rng" || !(in >> rng_)) return false;
    int topGameOver = 0;
    if (!(in >> label >> timeAccum_ >> topGameOver) || label != "clock") return false;
    gameOver_ = topGameOver != 0;

    explosions_.clear();
    dissolves_.clear();
    scorePopups_.clear();
    fanBlows_.clear();
    spawnAnims_.clear();
    events_.clear();
    moveAnim_ = MoveAnim{};
    pendingMove_ = false;
    lastMoveToX_ = lastMoveToY_ = -1;
    return true;
}
