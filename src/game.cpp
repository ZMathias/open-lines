#include "game.h"

#include <algorithm>
#include <queue>
#include <set>
#include <utility>

namespace {
constexpr int kPreviewSize = 9;   // MAX_NEXTBALLS
constexpr int kPreviewShown = 7;  // MAX_NEXTBALLS_SHOWN
}

Game::Game() {
    std::random_device rd;
    seed_ = rd();
    rng_.seed(seed_);
    for (auto& row : board_) for (auto& p : row) p = Piece{};
    fillPreview();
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
    fillPreview();
    undoStack_.clear();
    explosions_.clear();
    spawnAnims_.clear();
    events_.clear();
    moveAnim_ = MoveAnim{};

    placeStartBalls();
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

void Game::fillPreview() {
    while (preview_.size() < kPreviewSize) preview_.push_back(spawnPiece());
}

void Game::placeStartBalls() {
    // The original creates the starting pieces through the same preview
    // buffer: setStartNextBalls() fills NUMBER_OF_BALLS_ON_START pieces,
    // then setBallsOnBoard(true) drops those exact pieces onto the board.
    std::uniform_int_distribution<int> d(0, N - 1);
    int placed = 0;
    while (placed < level_.startBalls) {
        int x = 0, y = 0, randomIndex = 0;
        do {
            if (randomIndex > 2) {
                bool found = false;
                for (int sx = x; sx < N && !found; ++sx) {
                    for (int sy = y; sy < N; ++sy) {
                        if (board_[sy][sx].empty()) { x = sx; y = sy; found = true; break; }
                    }
                }
                if (found) break;
                randomIndex = 0;
            }
            x = d(rng_);
            y = d(rng_);
            ++randomIndex;
        } while (!board_[y][x].empty());

        if (preview_.empty()) fillPreview();
        board_[y][x] = preview_.front();
        preview_.erase(preview_.begin());
        fillPreview();
        spawnAnims_.push_back({x, y, 0});
        ++placed;
    }
}

void Game::spawn(int count) {
    std::uniform_int_distribution<int> d(0, N - 1);
    for (int i = 0; i < count; ++i) {
        if (boardFull()) break;
        int x = 0, y = 0, randomIndex = 0, guard = 0;
        do {
            if (randomIndex > 2) {
                bool found = false;
                for (int sx = x; sx < N && !found; ++sx) {
                    for (int sy = y; sy < N; ++sy) {
                        if (board_[sy][sx].empty()) { x = sx; y = sy; found = true; break; }
                    }
                }
                if (found) break;
                randomIndex = 0;
            }
            x = d(rng_);
            y = d(rng_);
            ++randomIndex;
        } while (!board_[y][x].empty() && ++guard < 512);
        if (!board_[y][x].empty()) break;

        if (preview_.empty()) fillPreview();
        board_[y][x] = preview_.front();
        preview_.erase(preview_.begin());
        fillPreview();
        spawnAnims_.push_back({x, y, 0});
    }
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

        board_[lastY][lastX] = board_[ballY][ballX];
        board_[ballY][ballX] = Piece{};
        spawnAnims_.push_back({lastX, lastY, 0});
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
                board_[c.y][c.x] = Piece{};
                addExplosion(c.x, c.y);
            }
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
        score_ += combo_ * sumBase;
        events_.push_back(Event::Clear);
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
    if (gameOver_ || path.size() < 2) {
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
    moveAnim_.duration = std::max(0.12f, 0.065f * float(path.size() - 1));
    moveAnim_.fx = fx;
    moveAnim_.fy = fy;
    moveAnim_.tx = tx;
    moveAnim_.ty = ty;
    moveAnim_.piece = p;
    moveAnim_.path = path;
    moves_ += 1;
    events_.push_back(Event::Move);

    if (resolveMatches()) {
        // The original re-fills the board if a clear (or a dynamite chain)
        // emptied it completely.
        bool empty = true;
        for (int y = 0; y < N && empty; ++y)
            for (int x = 0; x < N; ++x)
                if (!board_[y][x].empty()) { empty = false; break; }
        if (empty) spawn(nextNewBalls_);
        return true;
    }

    advanceSchedule();
    spawn(nextNewBalls_);
    if (boardFull()) {
        gameOver_ = true;
        events_.push_back(Event::GameOver);
    }
    return true;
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
    spawnAnims_.clear();
    moveAnim_ = MoveAnim{};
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
        if (moveAnim_.t >= moveAnim_.duration) moveAnim_.active = false;
    }
    for (auto& e : explosions_) e.t += dt;
    explosions_.erase(std::remove_if(explosions_.begin(), explosions_.end(),
                                     [](const Explosion& e) { return e.t >= 0.45f; }),
                      explosions_.end());
    for (auto& s : spawnAnims_) s.t += dt;
    spawnAnims_.erase(std::remove_if(spawnAnims_.begin(), spawnAnims_.end(),
                                     [](const SpawnAnim& s) { return s.t >= 0.22f; }),
                      spawnAnims_.end());
}

std::vector<Game::Event> Game::takeEvents() {
    std::vector<Event> out = std::move(events_);
    events_.clear();
    return out;
}
