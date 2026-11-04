#include "game.h"

#include <algorithm>
#include <queue>
#include <set>
#include <utility>

namespace {
constexpr int kPreviewSize = 8;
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
    struct Entry { Piece p; int weight; };
    std::vector<Entry> table;

    for (int c = 0; c < level_.regularColors; ++c) {
        Piece p; p.kind = PieceKind::Regular; p.color = c;
        table.push_back({p, 10});
    }

    auto add = [&](PieceKind kind, int weight, int color = -1, int color2 = -1, int mult = 1) {
        if (weight <= 0) return;
        Piece p; p.kind = kind; p.color = color; p.color2 = color2; p.mult = mult;
        table.push_back({p, weight});
    };

    add(PieceKind::Joker, level_.jokerProb);

    if (level_.twoColorProb > 0) {
        static const int pairs[3][2] = {{3, 5}, {2, 0}, {8, 1}}; // red/orange, green/yellow, blue/white
        std::uniform_int_distribution<int> d(0, 2);
        const int pair = d(rng_);
        Piece p; p.kind = PieceKind::TwoColor; p.color = pairs[pair][0]; p.color2 = pairs[pair][1];
        table.push_back({p, level_.twoColorProb});
    }

    add(PieceKind::Bucket, level_.bucketProb);
    add(PieceKind::Dynamite, level_.dynamiteProb);

    if (level_.multiplicatorProb > 0) {
        std::uniform_int_distribution<int> d(1, 6);
        const int roll = d(rng_);
        const int mult = roll <= 3 ? 3 : (roll <= 5 ? 6 : 9);
        Piece p; p.kind = PieceKind::Multiplier; p.mult = mult;
        table.push_back({p, level_.multiplicatorProb});
    }

    add(PieceKind::Fan, level_.propellerProb);

    if (level_.timeBased && level_.hourglassProb > 0) {
        add(PieceKind::Hourglass, level_.hourglassProb);
    }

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
    int placed = 0;
    int guard = 0;
    while (placed < level_.startBalls && guard < 5000) {
        ++guard;
        std::uniform_int_distribution<int> dx(0, N - 1), dy(0, N - 1);
        const int x = dx(rng_), y = dy(rng_);
        if (!board_[y][x].empty()) continue;
        board_[y][x] = spawnPiece();
        spawnAnims_.push_back({x, y, 0});
        ++placed;
    }
}

void Game::spawn(int count) {
    for (int i = 0; i < count; ++i) {
        std::vector<Cell> empty;
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                if (board_[y][x].empty()) empty.push_back({x, y});
        if (empty.empty()) break;

        std::uniform_int_distribution<int> d(0, int(empty.size()) - 1);
        const Cell c = empty[d(rng_)];
        if (preview_.empty()) fillPreview();
        board_[c.y][c.x] = preview_.front();
        preview_.erase(preview_.begin());
        fillPreview();
        spawnAnims_.push_back({c.x, c.y, 0});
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
    std::vector<Match> matches;
    std::set<std::string> seen;

    static const int dirs[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

    for (const auto& dir : dirs) {
        const int dx = dir[0], dy = dir[1];
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int px = x - dx, py = y - dy;
                if (px >= 0 && px < N && py >= 0 && py < N) continue; // not a line start

                std::vector<Cell> line;
                int cx = x, cy = y;
                while (cx >= 0 && cx < N && cy >= 0 && cy < N) {
                    line.push_back({cx, cy});
                    cx += dx;
                    cy += dy;
                }
                if (int(line.size()) < level_.minimumRowSize) continue;

                for (int color = 0; color < level_.regularColors; ++color) {
                    std::vector<Cell> run;
                    bool hasReal = false;

                    auto closeRun = [&]() {
                        if (int(run.size()) >= level_.minimumRowSize && hasReal) {
                            std::vector<int> ids;
                            ids.reserve(run.size());
                            for (const Cell& c : run) ids.push_back(c.y * N + c.x);
                            std::sort(ids.begin(), ids.end());
                            std::string key;
                            key.reserve(ids.size());
                            for (int id : ids) key.push_back(char(id));
                            if (seen.insert(key).second) {
                                Match m;
                                m.cells = run;
                                m.color = color;
                                m.diagonal = (dx != 0 && dy != 0);
                                matches.push_back(std::move(m));
                            }
                        }
                        run.clear();
                        hasReal = false;
                    };

                    for (const Cell& c : line) {
                        const Piece& p = board_[c.y][c.x];
                        if (!p.empty() && p.matches(color)) {
                            run.push_back(c);
                            if (p.hasRealColor(color)) hasReal = true;
                        } else {
                            closeRun();
                        }
                    }
                    closeRun();
                }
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

int Game::rowTimeBonus(int length) {
    switch (length) {
    case 6: return 4;
    case 7: return 9;
    case 8: return 15;
    case 9: return 22;
    case 10: return 30;
    default: return 0;
    }
}

int Game::comboTimeBonus(int combo) {
    if (combo <= 1) return 0;
    if (combo == 2) return 4;
    if (combo == 3) return 9;
    if (combo == 4) return 16;
    if (combo == 5) return 25;
    if (combo == 6) return 36;
    return 49;
}

void Game::addExplosion(int x, int y) {
    explosions_.push_back({x, y, 0});
}

void Game::applyMatches(const std::vector<Match>& matches) {
    std::vector<Cell> buckets;
    std::vector<Cell> fans;
    std::vector<int> dynamiteColors;
    bool hadExplosion = false;

    for (const Match& m : matches) {
        combo_ += 1;
        int maxMult = 1;
        for (const Cell& c : m.cells) {
            const Piece& p = board_[c.y][c.x];
            if (p.kind == PieceKind::Multiplier) maxMult = std::max(maxMult, p.mult);
        }

        const int base = baseScore(int(m.cells.size()), m.diagonal);
        score_ += base * combo_ * maxMult;
        if (level_.timeBased) {
            timeLeft_ += rowTimeBonus(int(m.cells.size()));
            timeLeft_ += comboTimeBonus(combo_);
        }

        bool hasDynamite = false;
        for (const Cell& c : m.cells) {
            const Piece& p = board_[c.y][c.x];
            if (p.kind == PieceKind::Bucket) buckets.push_back(c);
            if (p.kind == PieceKind::Fan) fans.push_back(c);
            if (p.kind == PieceKind::Dynamite) hasDynamite = true;
            if (p.kind == PieceKind::Hourglass) {
                timeLeft_ += 15;
                events_.push_back(Event::Hourglass);
            }
        }
        if (hasDynamite) dynamiteColors.push_back(m.color);

        for (const Cell& c : m.cells) {
            board_[c.y][c.x] = Piece{};
            addExplosion(c.x, c.y);
            hadExplosion = true;
        }
        events_.push_back(Event::Clear);
        if (combo_ > 1) events_.push_back(Event::Combo);
    }

    // Dynamite clears all remaining pieces of the row's color.
    for (int color : dynamiteColors) {
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                Piece& p = board_[y][x];
                if (!p.empty() && p.hasRealColor(color)) {
                    p = Piece{};
                    addExplosion(x, y);
                    hadExplosion = true;
                }
            }
        }
    }

    // Paint buckets recolor adjacent pieces.
    if (!buckets.empty()) {
        std::uniform_int_distribution<int> colorDist(0, std::max(0, level_.regularColors - 1));
        for (const Cell& b : buckets) {
            const int newColor = colorDist(rng_);
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    const int x = b.x + dx, y = b.y + dy;
                    if (x < 0 || y < 0 || x >= N || y >= N) continue;
                    if (board_[y][x].empty()) continue;
                    Piece p; p.kind = PieceKind::Regular; p.color = newColor;
                    board_[y][x] = p;
                    spawnAnims_.push_back({x, y, 0});
                }
            }
        }
        events_.push_back(Event::Bucket);
    }

    // Fans blow away adjacent pieces.
    if (!fans.empty()) {
        for (const Cell& f : fans) {
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    const int x = f.x + dx, y = f.y + dy;
                    if (x < 0 || y < 0 || x >= N || y >= N) continue;
                    if (board_[y][x].empty()) continue;
                    board_[y][x] = Piece{};
                    addExplosion(x, y);
                    hadExplosion = true;
                }
            }
        }
        events_.push_back(Event::Fan);
    }

    if (hadExplosion) events_.push_back(Event::Explosion);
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

    const std::vector<Match> matches = findMatches();
    if (!matches.empty()) {
        applyMatches(matches);
        return true;
    }

    combo_ = 0;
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
    explosions_.clear();
    spawnAnims_.clear();
    moveAnim_ = MoveAnim{};
    gameOver_ = false;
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
