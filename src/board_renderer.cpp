#include "board_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kAnimStepSec = 0.0456f;

float setNativeCellSize(const AlsLayout& layout) {
    if (layout.sizeSet == 1) return 36.0f;
    if (layout.sizeSet == 2) return 57.0f;
    return 80.0f;
}

} // namespace

BoardRenderer::BoardRenderer() : glintRng_(std::random_device{}()) {}

BoardRenderer::~BoardRenderer() {
    shutdown();
}

void BoardRenderer::resetIdleGlint() {
    glintActive_ = false;
    glintT_ = 0.0f;
    glintAccum_ = 0.0f;
}

void BoardRenderer::init(SDL_Renderer* renderer) {
    shutdown();
    renderer_ = renderer;
}

void BoardRenderer::shutdown() {
    renderer_ = nullptr;
}

void BoardRenderer::rebuildSprites(const Assets& assets) {
    // Original colour order: 0 black, 1 blue, 2 red, 3 white, 4 yellow,
    // 5 green, 6 orange, 7 lblue, 8 purple.
    static const char* regular[9] = {
        "black", "blue", "red", "white", "yellow",
        "green", "orange", "lblue", "purple"
    };
    for (int i = 0; i < 9; ++i) sprites_.regular[i] = assets.sprite(regular[i]);
    sprites_.twoColor[0] = assets.sprite("twocolorbluewhite");
    sprites_.twoColor[1] = assets.sprite("twocolorredorange");
    sprites_.twoColor[2] = assets.sprite("twocolorgreenyellow");
    sprites_.multiplier[0] = assets.sprite("3x");
    sprites_.multiplier[1] = assets.sprite("6x");
    sprites_.multiplier[2] = assets.sprite("9x");
    for (int i = 0; i < 5; ++i) {
        sprites_.propeller[i] = assets.sprite("propeller" + std::to_string(i));
    }
    for (int i = 0; i < 14; ++i) {
        sprites_.explosion[i] = assets.sprite("explosion" + std::to_string(i));
    }
    sprites_.joker = assets.sprite("joker");
    sprites_.dynamite = assets.sprite("dynamite");
    sprites_.paintBucket = assets.sprite("eimer");
    sprites_.hourglass = assets.sprite("hourglass");
    sprites_.magnet = assets.sprite("magnet");
    sprites_.empty = assets.sprite("empty");
    sprites_.title = assets.sprite("title0");
    particleSteps_ = std::max(1, assets.layout().particleSteps);
}

// Original: TFivepGame::OnTimerTick @ 0x004a1238 & random colored ball selector @ 0x005182f8.
// At 1 Hz while idle, rolls rand() % 3 == 0 and triggers an additive particle glint on a
// random regular colored ball.
void BoardRenderer::tickIdleGlint(float dt, const Game& game, bool reducedMotion, bool hasSelection) {
    if (dt <= 0.0f) return;

    if (reducedMotion) {
        resetIdleGlint();
        return;
    }

    if (glintActive_) {
        if (glintX_ < 0 || glintX_ >= Game::N || glintY_ < 0 || glintY_ >= Game::N ||
            game.at(glintX_, glintY_).kind != PieceKind::Regular) {
            glintActive_ = false;
            glintT_ = 0.0f;
            return;
        }
        glintT_ += dt;
        const float duration = float(std::max(1, particleSteps_)) * 0.06f;
        if (glintT_ >= duration) {
            glintActive_ = false;
            glintT_ = 0.0f;
        }
        return;
    }

    if (game.gameOver() || hasSelection || game.isBusy() || game.moveAnim().active) return;

    glintAccum_ += dt;
    while (glintAccum_ >= 1.0f) {
        glintAccum_ -= 1.0f;
        if ((glintRng_() % 3u) == 0u) {
            std::vector<Cell> regularCells;
            regularCells.reserve(Game::N * Game::N);
            for (int y = 0; y < Game::N; ++y) {
                for (int x = 0; x < Game::N; ++x) {
                    if (game.at(x, y).kind == PieceKind::Regular) {
                        regularCells.push_back(Cell{x, y});
                    }
                }
            }
            if (!regularCells.empty()) {
                const Cell& chosen = regularCells[size_t(glintRng_()) % regularCells.size()];
                glintActive_ = true;
                glintX_ = chosen.x;
                glintY_ = chosen.y;
                glintT_ = 0.0f;
                break;
            }
        }
    }
}

void BoardRenderer::triggerIdleGlintForTest(int x, int y) {
    if (x < 0 || x >= Game::N || y < 0 || y >= Game::N) return;
    glintActive_ = true;
    glintX_ = x;
    glintY_ = y;
    glintT_ = 0.0f;
    glintAccum_ = 0.0f;
}

const Sprite* BoardRenderer::pieceSprite(const Piece& p, float animTime, bool reducedMotion) const {
    switch (p.kind) {
    case PieceKind::Regular:
        return &sprites_.regular[std::clamp(p.color, 0, 8)];
    case PieceKind::TwoColor:
        // Original TwoColor subclasses keep immutable color2 (3=blue/white,
        // 4=green/yellow, 6=red/orange) even when PaintBucket repaints color.
        if (p.color2 == 3) return &sprites_.twoColor[0];
        if (p.color2 == 4) return &sprites_.twoColor[2];
        return &sprites_.twoColor[1];
    case PieceKind::Joker: return &sprites_.joker;
    case PieceKind::Dynamite: return &sprites_.dynamite;
    case PieceKind::PaintBucket: return &sprites_.paintBucket;
    case PieceKind::Multiplier:
        if (p.mult == 3) return &sprites_.multiplier[0];
        if (p.mult == 6) return &sprites_.multiplier[1];
        return &sprites_.multiplier[2];
    case PieceKind::Hourglass: return &sprites_.hourglass;
    case PieceKind::Magnet: return &sprites_.magnet;
    case PieceKind::Propeller: {
        const int frame = reducedMotion ? 0 : int(std::max(0.0f, animTime) / kAnimStepSec) % 5;
        return &sprites_.propeller[frame];
    }
    default: return nullptr;
    }
}

void BoardRenderer::drawPiece(UiDraw& ui, const Assets& assets, const Piece& p,
                              float x, float y, float scale, float animTime,
                              bool reducedMotion, bool colorblind) const {
    if (p.empty() || scale <= 0.0f) return;
    const float cell = float(assets.layout().cell);
    const Sprite* s = pieceSprite(p, animTime, reducedMotion);
    SDL_Texture* tex = (s && s->valid) ? assets.textureFor(*s) : nullptr;
    if (!s || !s->valid || !tex) {
        SDL_FRect r{x + cell * 0.12f, y + cell * 0.12f, cell * 0.76f, cell * 0.76f};
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 200, 200, 200, 220);
        SDL_RenderFillRect(renderer_, &r);
        return;
    }
    const float w = cell * scale;
    const float ox = x + (cell - w) * 0.5f;
    const float oy = y + (cell - w) * 0.5f;
    SDL_FRect dst{ox, oy, w, w};
    SDL_RenderTexture(renderer_, tex, &s->src, &dst);

    if (colorblind && scale >= 0.45f &&
        (p.kind == PieceKind::Regular || p.kind == PieceKind::TwoColor)) {
        static const char* letters[9] = {"K", "B", "R", "W", "Y", "G", "O", "L", "P"};
        std::string letter;
        if (p.kind == PieceKind::TwoColor) {
            letter = std::string(letters[std::clamp(p.color, 0, 8)]) + "/" +
                     letters[std::clamp(p.color2, 0, 8)];
        } else {
            letter = letters[std::clamp(p.color, 0, 8)];
        }
        const float factor = (p.kind == PieceKind::TwoColor) ? 0.25f : 0.34f;
        const int sz = std::clamp(int(std::lround(w * factor)), 9, 26);
        const float lh = ui.lineHeight(sz);
        ui.drawTextShadow(letter, x + cell * 0.5f, y + (cell - lh) * 0.5f, sz,
                          SDL_Color{255, 255, 255, 255}, 1);
    }
}

void BoardRenderer::drawBoardPiece(UiDraw& ui, const Assets& assets, const Game& game,
                                   const BoardViewState& state, int x, int y, const Piece& p) const {
    const AlsLayout& L = assets.layout();
    const float px = float(L.boardX + x * L.cell);
    const float py = float(L.boardY + y * L.cell);
    float scale = 1.0f;
    if (!state.reducedMotion) {
        for (const SpawnAnim& s : game.spawnAnims()) {
            if (s.x == x && s.y == y) {
                const float t = std::min(1.0f, s.t / 0.73f);
                scale = 0.10f + 0.90f * t;
                break;
            }
        }
    }
    drawPiece(ui, assets, p, px, py, scale, state.animTime, state.reducedMotion, state.colorblind);
}

void BoardRenderer::drawDissolveSparkle(const Assets& assets, float cx, float cy, float u) const {
    SDL_Texture* tex = assets.glitzernTexture();
    if (!tex) return;
    const AlsLayout& L = assets.layout();
    const Texture& gt = assets.glitzernTextureSize();

    float scale = 1.0f;
    float rot = 0.0f;
    if (u < 0.5f) {
        const float v = u / 0.5f;
        scale = 0.231f + 0.769f * v;
        rot = 83.0f * v;
    } else {
        const float v = (u - 0.5f) / 0.5f;
        scale = 1.0f - 0.769f * v;
        rot = 83.0f + 83.0f * v;
    }
    const float alpha = u < 0.9f ? 1.0f : std::clamp((1.0f - u) / 0.1f, 0.0f, 1.0f);

    cx += float(L.cell) * 0.16f;
    cy += float(L.cell) * 0.16f;

    const float w = float(L.cell) * 0.625f * scale;
    const float h = w * float(std::max(1, gt.h)) / float(std::max(1, gt.w));
    SDL_FRect dst{cx - w * 0.5f, cy - h * 0.5f, w, h};
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_ADD);
    SDL_SetTextureAlphaMod(tex, Uint8(std::clamp(alpha, 0.0f, 1.0f) * 255.0f));
    SDL_RenderTextureRotated(renderer_, tex, nullptr, &dst, rot, nullptr, SDL_FLIP_NONE);
    SDL_SetTextureAlphaMod(tex, 255);
}

void BoardRenderer::drawMovePath(const Assets& assets, const std::vector<Cell>& path,
                                 float animTime, bool reducedMotion) const {
    if (path.size() < 2) return;
    const AlsLayout& L = assets.layout();
    const float pulse = reducedMotion ? 1.0f : (0.88f + 0.12f * std::sin(animTime * 4.5f));
    const Uint8 fillAlpha = Uint8(std::clamp(108.0f * pulse, 0.0f, 255.0f));
    const Uint8 borderAlpha = Uint8(std::clamp(192.0f * pulse, 0.0f, 255.0f));
    const float u = float(L.cell) / 36.0f;
    const float inset = std::max(1.0f, 1.0f * u);

    const Sprite high = assets.sprite("emptyhigh");
    SDL_Texture* highTex = (high.valid) ? assets.textureFor(high) : nullptr;
    for (size_t i = 1; i < path.size(); ++i) {
        SDL_FRect r{float(L.boardX + path[i].x * L.cell),
                    float(L.boardY + path[i].y * L.cell),
                    float(L.cell), float(L.cell)};
        if (highTex) {
            SDL_RenderTexture(renderer_, highTex, &high.src, &r);
        }
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 18, 68, 158, fillAlpha);
        SDL_RenderFillRect(renderer_, &r);

        SDL_FRect inner{r.x + inset, r.y + inset,
                        std::max(1.0f, r.w - inset * 2.0f),
                        std::max(1.0f, r.h - inset * 2.0f)};
        SDL_SetRenderDrawColor(renderer_, 14, 52, 132, borderAlpha);
        SDL_RenderRect(renderer_, &inner);
    }
}

void BoardRenderer::drawCellHighlight(const Assets& assets, int x, int y,
                                      SDL_Color color, bool fill) const {
    const AlsLayout& L = assets.layout();
    const float u = float(L.cell) / 36.0f;
    const float inset = std::max(1.0f, 1.0f * u);
    SDL_FRect r{float(L.boardX + x * L.cell) + inset, float(L.boardY + y * L.cell) + inset,
                float(L.cell) - inset * 2.0f, float(L.cell) - inset * 2.0f};
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    if (fill) {
        SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
        SDL_RenderFillRect(renderer_, &r);
    }
    const Uint8 outlineAlpha = fill ? 220 : color.a;
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, outlineAlpha);
    SDL_RenderRect(renderer_, &r);
    SDL_FRect r2{r.x + inset, r.y + inset,
                 std::max(1.0f, r.w - inset * 2.0f),
                 std::max(1.0f, r.h - inset * 2.0f)};
    SDL_RenderRect(renderer_, &r2);
}

void BoardRenderer::drawSelectionGlow(const Assets& assets, const BoardViewState& state) const {
    const Texture& glow = assets.glowTexture();
    if (!glow.tex || glow.w <= 0 || glow.h <= 0) return;

    const AlsLayout& L = assets.layout();
    const int steps = std::max(1, L.glowSteps);
    float u = 0.5f;
    if (!state.reducedMotion) {
        const float halfPeriod = float(steps) * kAnimStepSec;
        if (L.selectionPingPong) {
            const float period = halfPeriod * 2.0f;
            const float phase = std::fmod(std::max(0.0f, state.animTime), period);
            u = phase <= halfPeriod ? (phase / halfPeriod)
                                    : (2.0f - phase / halfPeriod);
        } else {
            const float phase = std::fmod(std::max(0.0f, state.animTime), halfPeriod);
            u = phase / halfPeriod;
        }
        u = std::clamp(u, 0.0f, 1.0f);
    }

    const float scale = L.glowStartScale + (L.glowEndScale - L.glowStartScale) * u;
    const float setCell = setNativeCellSize(L);
    const float cellRatio = setCell > 0.0f ? (float(L.cell) / setCell) : 1.0f;
    const float invPackX = L.sheetScaleX > 0.0f ? (1.0f / L.sheetScaleX) : 1.0f;
    const float invPackY = L.sheetScaleY > 0.0f ? (1.0f / L.sheetScaleY) : 1.0f;
    const float w = float(glow.w) * invPackX * cellRatio * scale;
    const float h = float(glow.h) * invPackY * cellRatio * scale;
    const float cx = float(L.boardX + state.selectedX * L.cell) + float(L.cell) * 0.5f;
    const float cy = float(L.boardY + state.selectedY * L.cell) + float(L.cell) * 0.5f;
    SDL_FRect dst{cx - w * 0.5f, cy - h * 0.5f, w, h};
    SDL_SetTextureBlendMode(glow.tex, SDL_BLENDMODE_ADD);
    SDL_SetTextureAlphaMod(glow.tex, 255);
    SDL_RenderTexture(renderer_, glow.tex, nullptr, &dst);
}

void BoardRenderer::drawIdleGlint(const Assets& assets, const Game& game) const {
    if (!glintActive_) return;
    if (glintX_ < 0 || glintX_ >= Game::N || glintY_ < 0 || glintY_ >= Game::N ||
        game.at(glintX_, glintY_).kind != PieceKind::Regular) {
        return;
    }
    const Texture& pt = assets.particleTexture();
    if (!pt.tex || pt.w <= 0 || pt.h <= 0) return;

    const AlsLayout& L = assets.layout();
    const int steps = std::max(1, L.particleSteps);
    const float duration = float(steps) * 0.06f;
    const float u = std::clamp(glintT_ / duration, 0.0f, 1.0f);
    const float alpha = std::sin(u * kPi);
    if (alpha <= 0.004f) return;

    const float setCell = setNativeCellSize(L);
    const float cellRatio = setCell > 0.0f ? (float(L.cell) / setCell) : 1.0f;
    const float invPackX = L.sheetScaleX > 0.0f ? (1.0f / L.sheetScaleX) : 1.0f;
    const float invPackY = L.sheetScaleY > 0.0f ? (1.0f / L.sheetScaleY) : 1.0f;
    const float w = float(pt.w) * invPackX * cellRatio;
    const float h = float(pt.h) * invPackY * cellRatio;
    const float cx = float(L.boardX + glintX_ * L.cell) + float(L.cell) * 0.5f +
                     float(L.ballSfx1OffsetX) * cellRatio;
    const float cy = float(L.boardY + glintY_ * L.cell) + float(L.cell) * 0.5f +
                     float(L.ballSfx1OffsetY) * cellRatio;
    SDL_FRect dst{cx - w * 0.5f, cy - h * 0.5f, w, h};

    SDL_SetTextureBlendMode(pt.tex, SDL_BLENDMODE_ADD);
    SDL_SetTextureAlphaMod(pt.tex, Uint8(std::clamp(alpha, 0.0f, 1.0f) * 255.0f));
    SDL_RenderTexture(renderer_, pt.tex, nullptr, &dst);
    SDL_SetTextureAlphaMod(pt.tex, 255);
}

void BoardRenderer::drawHud(UiDraw& ui, const Assets& assets, const Game& game,
                            const BoardViewState& state) const {
    const AlsLayout& L = assets.layout();

    if (!assets.hasOriginalArt()) {
        ui.drawText("SCORE", 10.0f, 120.0f, 10, SDL_Color{220, 230, 245, 200});
        ui.drawText("NEXT", float(L.previewX), float(L.previewY - L.cell / 2) - 18.0f, 10,
                    SDL_Color{220, 230, 245, 200}, 1);
        if (game.timeBased()) {
            ui.drawText("TIME", 10.0f, 205.0f, 10, SDL_Color{220, 230, 245, 200});
        }
        const SDL_FRect sfxRect = soundButtonRect(assets);
        ui.drawModernBadge(sfxRect, "SFX", 10,
                           state.sfxOn ? SDL_Color{28, 68, 118, 220} : SDL_Color{34, 40, 52, 190},
                           SDL_Color{88, 140, 200, 220},
                           state.sfxOn ? SDL_Color{235, 244, 255, 255} : SDL_Color{130, 142, 160, 220});
        const SDL_FRect musRect = musicButtonRect(assets);
        ui.drawModernBadge(musRect, "MUS", 10,
                           state.musicOn ? SDL_Color{28, 68, 118, 220} : SDL_Color{34, 40, 52, 190},
                           SDL_Color{88, 140, 200, 220},
                           state.musicOn ? SDL_Color{235, 244, 255, 255} : SDL_Color{130, 142, 160, 220});
    } else {
        auto spriteW = [](const Sprite& s) {
            return s.logicalW > 0.0f ? s.logicalW : s.src.w;
        };
        auto spriteH = [](const Sprite& s) {
            return s.logicalH > 0.0f ? s.logicalH : s.src.h;
        };
        auto drawCaption = [&](const char* name, int x, int y) {
            Sprite s = assets.sprite(name);
            if (!s.valid || !assets.sheet()) return;
            SDL_FRect dst{float(x), float(y), spriteW(s), spriteH(s)};
            SDL_RenderTexture(renderer_, assets.sheet(), &s.src, &dst);
        };
        const bool hdTtf = L.isHdPack() && ui.hasFont();
        const float u = float(L.cell) / 80.0f;
        const SDL_Color blueFill{18, 108, 240, 255};
        const SDL_Color whiteOutline{255, 255, 255, 255};
        if (hdTtf) {
            const float capOutline = std::max(1.5f, 2.8f * u);
            const int scoreCapSize = std::max(12, int(std::lround(33.0f * u)));
            const Sprite scSpr = assets.sprite("scorecaption0");
            const float scH = scSpr.valid ? spriteH(scSpr) : (62.0f * u);
            const float scY = float(L.scoreCaptionY) +
                              std::max(0.0f, scH - ui.lineHeight(scoreCapSize, true)) * 0.5f;
            ui.drawTextOutlined("Score:", float(L.scoreX), scY, scoreCapSize,
                                blueFill, whiteOutline, 1, capOutline, 0.35f, true);

            const int nextCapSize = std::max(11, int(std::lround(27.0f * u)));
            const Sprite pcSpr = assets.sprite("previewcaption0");
            const float pcH = pcSpr.valid ? spriteH(pcSpr) : (84.0f * u);
            const float lineStep = ui.lineHeight(nextCapSize, true) * 0.90f;
            const float blockH = ui.lineHeight(nextCapSize, true) + lineStep;
            const float ny = float(L.previewCaptionY) +
                             std::max(0.0f, pcH - blockH) * 0.5f;
            ui.drawTextOutlined("Next", float(L.previewX), ny, nextCapSize,
                                blueFill, whiteOutline, 1, capOutline, 0.35f, true);
            ui.drawTextOutlined("Balls:", float(L.previewX), ny + lineStep, nextCapSize,
                                blueFill, whiteOutline, 1, capOutline, 0.35f, true);

            if (game.timeBased()) {
                const int timeCapSize = std::max(11, int(std::lround(31.0f * u)));
                const Sprite tcSpr = assets.sprite("timecaption0");
                const float tcH = tcSpr.valid ? spriteH(tcSpr) : (58.0f * u);
                const float ty = float(L.timeCaptionY) +
                                 std::max(0.0f, tcH - ui.lineHeight(timeCapSize, true)) * 0.5f;
                ui.drawTextOutlined("Time left:", float(L.timeX), ty, timeCapSize,
                                    blueFill, whiteOutline, 1, capOutline, 0.35f, true);
            }
        } else {
            drawCaption("scorecaption0", L.scoreCaptionX, L.scoreCaptionY);
            drawCaption("previewcaption0", L.previewCaptionX, L.previewCaptionY);
            if (game.timeBased()) {
                drawCaption("timecaption0", L.timeCaptionX, L.timeCaptionY);
            }
        }
        drawCaption(state.sfxOn ? "soundbutton_enabled" : "soundbutton_disabled",
                    L.soundButtonX, L.soundButtonY);
        drawCaption(state.musicOn ? "musicbutton_enabled" : "musicbutton_disabled",
                    L.musicButtonX, L.musicButtonY);
    }

    const bool hdTtf = L.isHdPack() && ui.hasFont();
    const float u = float(L.cell) / 80.0f;
    const float digitOutline = std::max(1.5f, 3.0f * u);
    const int digitSize = std::max(14, int(std::lround(44.0f * u)));

    char scoreBuf[32];
    std::snprintf(scoreBuf, sizeof(scoreBuf), "%d", game.score());
    const float scoreScale = 0.92f;
    if (hdTtf) {
        ui.drawTextOutlined(scoreBuf, float(L.scoreX),
                            float(L.scoreY) - ui.lineHeight(digitSize, true) * 0.5f,
                            digitSize, SDL_Color{18, 108, 240, 255},
                            SDL_Color{255, 255, 255, 255}, 1, digitOutline, 0.35f, true);
    } else {
        ui.drawBitmapTextOutlined(
            scoreBuf,
            float(L.scoreX) - ui.bitmapWidth(scoreBuf, scoreScale) * 0.5f,
            float(L.scoreY) - ui.bitmapHeight(scoreBuf, scoreScale) * 0.5f,
            scoreScale, SDL_Color{30, 120, 245, 255}, SDL_Color{255, 255, 255, 255});
    }

    if (state.comboDisplay > 1) {
        const float t = std::clamp(state.comboIn, 0.0f, 1.0f);
        const float c1 = 1.70158f;
        const float c3 = c1 + 1.0f;
        const float uEase = t - 1.0f;
        const float ease = state.reducedMotion ? 1.0f : (1.0f + c3 * uEase * uEase * uEase + c1 * uEase * uEase);
        const float out = 1.0f - std::clamp(state.comboOut, 0.0f, 1.0f);
        const float baseScale = game.timeBased() ? 0.84f : 1.0f;
        const float scale = baseScale * (0.55f + 0.45f * ease) * (0.85f + 0.15f * out);
        const float alpha = (state.reducedMotion ? 1.0f : std::min(1.0f, t * 2.5f)) * out;
        const std::string combo = "x" + std::to_string(state.comboDisplay);
        const float baseY = game.timeBased()
                                ? (float(L.timeBewellY) + std::round(103.0f * L.timeBewellScale) + 6.0f)
                                : (float(L.scoreY) + float(L.cell) * 0.45f);
        const float y = baseY + (1.0f - ease) * (float(L.cell) * 0.20f);
        const Uint8 a = Uint8(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
        if (a > 0) {
            if (hdTtf) {
                const int comboSize = std::max(12, int(std::lround(38.0f * u * scale)));
                ui.drawTextOutlined(combo, float(L.scoreX), y, comboSize,
                                    SDL_Color{255, 225, 120, a},
                                    SDL_Color{16, 36, 76, a}, 1,
                                    std::max(1.2f, 2.2f * u), 0.45f);
            } else {
                const float w = ui.bitmapWidth(combo, scale);
                const float x = float(L.scoreX) - w * 0.5f;
                ui.drawBitmapText(combo, x + 2.0f, y + 2.0f, scale,
                                  SDL_Color{0, 0, 0, Uint8(int(a) * 3 / 5)});
                ui.drawBitmapText(combo, x, y, scale, SDL_Color{255, 225, 120, a});
            }
        }
    }

    if (game.timeBased()) {
        if (assets.hasOriginalArt() && assets.sheet()) {
            Sprite bw = assets.sprite("timebewell");
            if (!bw.valid) {
                bw.logicalW = 281.0f;
                bw.logicalH = 103.0f;
                bw.src = SDL_FRect{19.0f * L.sheetScaleX, 257.0f * L.sheetScaleY,
                                   281.0f * L.sheetScaleX, 103.0f * L.sheetScaleY};
                bw.valid = true;
                bw.sheet = SpriteSheet::Background;
            }
            const float bwW = bw.logicalW > 0.0f ? bw.logicalW : bw.src.w;
            const float bwH = bw.logicalH > 0.0f ? bw.logicalH : bw.src.h;
            const float bwScale = (L.timeBewellScale > 0.0f) ? L.timeBewellScale : 1.0f;
            SDL_FRect dst{float(L.timeBewellX), float(L.timeBewellY),
                          std::round(bwW * bwScale), std::round(bwH * bwScale)};
            SDL_ScaleMode prevMode = SDL_SCALEMODE_NEAREST;
            const bool scaled = std::abs(bwScale - 1.0f) > 0.001f || L.isHdPack();
            if (scaled) {
                SDL_GetTextureScaleMode(assets.sheet(), &prevMode);
                SDL_SetTextureScaleMode(assets.sheet(), SDL_SCALEMODE_LINEAR);
            }
            SDL_RenderTexture(renderer_, assets.sheet(), &bw.src, &dst);
            if (scaled) {
                SDL_SetTextureScaleMode(assets.sheet(), prevMode);
            }
        }
        const int t = std::max(0, game.timeLeft());
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d:%02d", t / 60, t % 60);
        const SDL_Color c = t <= 10 ? SDL_Color{235, 60, 50, 255} : SDL_Color{18, 108, 240, 255};
        if (hdTtf) {
            ui.drawTextOutlined(buf, float(L.timeX),
                                float(L.timeY) - ui.lineHeight(digitSize, true) * 0.5f,
                                digitSize, c, SDL_Color{255, 255, 255, 255}, 1,
                                digitOutline, 0.35f, true);
        } else {
            ui.drawBitmapTextOutlined(
                buf,
                float(L.timeX) - ui.bitmapWidth(buf, scoreScale) * 0.5f,
                float(L.timeY) - ui.bitmapHeight(buf, scoreScale) * 0.5f,
                scoreScale, c, SDL_Color{255, 255, 255, 255});
        }
    }

    const auto& preview = game.preview();
    const int shownPreview = std::min(int(preview.size()), L.maxPreview);
    for (int i = 0; i < shownPreview; ++i) {
        const float px = float(L.previewX - L.cell / 2);
        const float py = float(L.previewY - L.cell / 2 + i * (L.cell + L.previewGap));
        drawPiece(ui, assets, preview[i], px, py, 1.0f, state.animTime,
                  state.reducedMotion, state.colorblind);
    }
}

void BoardRenderer::render(UiDraw& ui, const Assets& assets, const Game& game,
                           const BoardViewState& state, int canvasW, int canvasH) {
    if (!renderer_) return;
    const AlsLayout& L = assets.layout();
    particleSteps_ = std::max(1, L.particleSteps);

    if (assets.background()) {
        SDL_FRect dst{0.0f, 0.0f, float(canvasW), float(canvasH)};
        SDL_RenderTexture(renderer_, assets.background(), nullptr, &dst);
    } else {
        ui.drawGradientRect(0.0f, 0.0f, float(canvasW), float(canvasH),
                            SDL_Color{20, 28, 44, 255}, SDL_Color{10, 14, 24, 255});
    }

    const Sprite& empty = sprites_.empty;
    SDL_Texture* emptyTex = (empty.valid) ? assets.textureFor(empty) : nullptr;
    for (int y = 0; y < Game::N; ++y) {
        for (int x = 0; x < Game::N; ++x) {
            SDL_FRect r{float(L.boardX + x * L.cell), float(L.boardY + y * L.cell),
                        float(L.cell), float(L.cell)};
            if (emptyTex) {
                SDL_RenderTexture(renderer_, emptyTex, &empty.src, &r);
            } else {
                SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(renderer_, 150, 160, 175, 255);
                SDL_RenderFillRect(renderer_, &r);
                SDL_SetRenderDrawColor(renderer_, 70, 82, 102, 90);
                SDL_RenderRect(renderer_, &r);
            }
        }
    }

    const bool hasSelection =
        state.selectedX >= 0 && state.selectedX < Game::N &&
        state.selectedY >= 0 && state.selectedY < Game::N &&
        !game.at(state.selectedX, state.selectedY).empty();

    const bool hoverValid =
        state.hasHover &&
        state.hoverX >= 0 && state.hoverX < Game::N &&
        state.hoverY >= 0 && state.hoverY < Game::N;

    bool pathDrawn = false;
    bool hoveredUnreachable = false;
    if (state.pathPreview && hasSelection && hoverValid &&
        !(state.hoverX == state.selectedX && state.hoverY == state.selectedY) &&
        game.at(state.hoverX, state.hoverY).empty()) {
        const std::vector<Cell> path =
            game.findPath(state.selectedX, state.selectedY, state.hoverX, state.hoverY);
        if (path.size() >= 2) {
            drawMovePath(assets, path, state.animTime, state.reducedMotion);
            pathDrawn = true;
        } else {
            drawCellHighlight(assets, state.hoverX, state.hoverY,
                              SDL_Color{255, 90, 90, 180}, false);
            hoveredUnreachable = true;
        }
    }

    const bool haveGlowTex = assets.glowTexture().tex != nullptr;
    if (hasSelection && haveGlowTex && L.selectionGlowBelow) {
        drawSelectionGlow(assets, state);
    }

    for (int y = 0; y < Game::N; ++y) {
        for (int x = 0; x < Game::N; ++x) {
            const Piece& p = game.at(x, y);
            if (p.empty()) continue;
            if (game.moveAnim().active && game.moveAnim().tx == x && game.moveAnim().ty == y) continue;
            bool blown = false;
            for (const PropellerPush& b : game.propellerPushes()) {
                if (b.toX == x && b.toY == y) {
                    blown = true;
                    break;
                }
            }
            if (blown) continue;
            drawBoardPiece(ui, assets, game, state, x, y, p);
        }
    }

    if (game.moveAnim().active) {
        const auto& m = game.moveAnim();
        if (m.path.size() >= 2) {
            const float u = std::clamp(m.t / std::max(0.001f, m.duration), 0.0f, 1.0f);
            const float pos = u * float(m.path.size() - 1);
            const int seg = std::min(int(pos), int(m.path.size()) - 2);
            const float f = pos - float(seg);
            const Cell& a = m.path[size_t(seg)];
            const Cell& b = m.path[size_t(seg + 1)];
            const float cx = float(a.x) + float(b.x - a.x) * f;
            const float cy = float(a.y) + float(b.y - a.y) * f;
            const float px = float(L.boardX) + cx * float(L.cell);
            const float py = float(L.boardY) + cy * float(L.cell) -
                             std::sin(f * kPi) * (float(L.cell) / 36.0f * 1.2f);
            drawPiece(ui, assets, m.piece, px, py, 1.0f, state.animTime,
                      state.reducedMotion, state.colorblind);
        } else {
            float t = std::min(1.0f, m.t / std::max(0.001f, m.duration));
            t = 1.0f - (1.0f - t) * (1.0f - t);
            const float px = float(L.boardX) + (float(m.fx) + float(m.tx - m.fx) * t) * float(L.cell);
            const float py = float(L.boardY) + (float(m.fy) + float(m.ty - m.fy) * t) * float(L.cell);
            drawPiece(ui, assets, m.piece, px, py, 1.0f, state.animTime,
                      state.reducedMotion, state.colorblind);
        }
    }

    for (const PropellerPush& b : game.propellerPushes()) {
        const float u = std::clamp(b.t / std::max(0.001f, b.duration), 0.0f, 1.0f);
        const float cx = float(b.fromX) + float(b.toX - b.fromX) * u;
        const float cy = float(b.fromY) + float(b.toY - b.fromY) * u;
        drawPiece(ui, assets, b.piece, float(L.boardX) + cx * float(L.cell),
                  float(L.boardY) + cy * float(L.cell), 1.0f, state.animTime,
                  state.reducedMotion, state.colorblind);
    }

    for (const Dissolve& d : game.dissolves()) {
        const float u = std::clamp(d.t / 0.73f, 0.0f, 1.0f);
        const float px = float(L.boardX + d.x * L.cell);
        const float py = float(L.boardY + d.y * L.cell);
        drawPiece(ui, assets, d.piece, px, py, 1.0f - u, state.animTime,
                  state.reducedMotion, state.colorblind);
    }

    if (hasSelection) {
        if (haveGlowTex && !L.selectionGlowBelow) {
            drawSelectionGlow(assets, state);
        } else if (!haveGlowTex) {
            drawCellHighlight(assets, state.selectedX, state.selectedY,
                              SDL_Color{255, 230, 120, 45}, true);
        }
    }

    drawIdleGlint(assets, game);

    if (!game.explosions().empty() && assets.ballAtlas()) {
        for (const Explosion& e : game.explosions()) {
            const int frame = std::clamp(int(e.t / 0.64f * 14.0f), 0, 13);
            const Sprite& s = sprites_.explosion[frame];
            SDL_Texture* tex = (s.valid) ? assets.textureFor(s) : nullptr;
            if (!tex) continue;
            SDL_FRect dst{float(L.boardX + e.x * L.cell), float(L.boardY + e.y * L.cell),
                          float(L.cell), float(L.cell)};
            SDL_RenderTexture(renderer_, tex, &s.src, &dst);
        }
    }

    // Original: TFivepGame::ResolveDissolveAndScore @ 0x004a2a7c
    const bool hdTtfPopups = L.isHdPack() && ui.hasFont();
    const float uCell = float(L.cell) / 80.0f;
    for (const ScorePopup& p : game.scorePopups()) {
        const float u = std::clamp(p.t / 1.10f, 0.0f, 1.0f);
        const float alpha = u < 0.90f ? 1.0f : std::clamp((1.0f - u) / 0.10f, 0.0f, 1.0f);
        const std::string text = (p.combo > 1)
            ? (std::to_string(p.basePoints) + "x" + std::to_string(p.combo))
            : std::to_string(p.basePoints > 0 ? p.basePoints : p.points);
        const float cx = float(L.boardX + p.x * L.cell) + float(L.cell) * 0.5f;
        const float cy = float(L.boardY + p.y * L.cell) + float(L.cell) * 0.5f;
        const Uint8 a = Uint8(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
        if (a > 0) {
            if (hdTtfPopups) {
                const int popSize = std::max(13, int(std::lround(38.0f * uCell)));
                ui.drawTextOutlined(text, cx, cy - ui.lineHeight(popSize, true) * 0.5f,
                                    popSize, SDL_Color{18, 108, 240, a},
                                    SDL_Color{255, 255, 255, a}, 1,
                                    std::max(1.4f, 2.5f * uCell), 0.35f, true);
            } else {
                const float scale = 0.92f;
                const float w = ui.bitmapWidth(text, scale);
                const float h = ui.bitmapHeight(text, scale);
                ui.drawBitmapTextOutlined(text, cx - w * 0.5f, cy - h * 0.5f, scale,
                                          SDL_Color{30, 120, 245, a},
                                          SDL_Color{255, 255, 255, a});
            }
        }
        drawDissolveSparkle(assets, cx, cy, u);
    }

    if (hoverValid && !(state.hoverX == state.selectedX && state.hoverY == state.selectedY) &&
        !hoveredUnreachable && !pathDrawn) {
        drawCellHighlight(assets, state.hoverX, state.hoverY,
                          SDL_Color{150, 200, 255, 35}, true);
    }

    drawHud(ui, assets, game, state);

    const Sprite& title = sprites_.title;
    if (title.valid && assets.titleTexture()) {
        const float tw = title.logicalW > 0.0f ? title.logicalW : title.src.w;
        const float th = title.logicalH > 0.0f ? title.logicalH : title.src.h;
        SDL_FRect dst{float(L.titleX), float(L.titleY), tw, th};
        SDL_RenderTexture(renderer_, assets.titleTexture(), &title.src, &dst);
    } else if (!assets.hasOriginalArt()) {
        ui.drawTextShadow("ARCADE LINES", 10.0f, 10.0f, 24, SDL_Color{235, 245, 255, 255});
    }

    // Hint Cloud (bluestar_cloud.tga, 0x004a3d44).
    if (state.hasHintOffer && assets.cloudTexture().tex) {
        const SDL_FRect dst = hintCloudRect(assets, state.hintCloudProgress,
                                            state.hintCloudIdleTime, canvasW, canvasH,
                                            state.reducedMotion);
        if (dst.w > 0.0f && dst.h > 0.0f) {
            SDL_Texture* tex = assets.cloudTexture().tex;
            const float alpha = std::clamp(state.hintCloudProgress * 2.5f, 0.25f, 1.0f);
            SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(tex, Uint8(alpha * 255.0f));
            SDL_RenderTexture(renderer_, tex, nullptr, &dst);
            SDL_SetTextureAlphaMod(tex, 255);
        }
    }
}

bool BoardRenderer::cellAt(const Assets& assets, float canvasX, float canvasY, int& cx, int& cy) const {
    const AlsLayout& L = assets.layout();
    if (L.cell <= 0) return false;
    if (canvasX < float(L.boardX) || canvasY < float(L.boardY)) return false;
    const int x = int((canvasX - float(L.boardX)) / float(L.cell));
    const int y = int((canvasY - float(L.boardY)) / float(L.cell));
    if (x < 0 || y < 0 || x >= Game::N || y >= Game::N) return false;
    cx = x;
    cy = y;
    return true;
}

SDL_FRect BoardRenderer::hintCloudRect(const Assets& assets, float hintCloudProgress,
                                       float hintCloudIdleTime, int canvasW, int canvasH,
                                       bool reducedMotion) const {
    const Texture& cloud = assets.cloudTexture();
    if (!cloud.tex || cloud.w <= 0 || cloud.h <= 0) {
        return SDL_FRect{0.0f, 0.0f, 0.0f, 0.0f};
    }
    const AlsLayout& L = assets.layout();
    const float p = std::clamp(hintCloudProgress, 0.0f, 1.0f);
    const float baseScale = L.cloudStartScale + (L.cloudEndScale - L.cloudStartScale) * p;
    const float pulse = reducedMotion ? 1.0f : (1.0f + 0.04f * std::sin(hintCloudIdleTime * 3.2f));
    const float scale = std::max(0.05f, baseScale * pulse);
    const float invPackX = L.sheetScaleX > 0.0f ? (1.0f / L.sheetScaleX) : 1.0f;
    const float invPackY = L.sheetScaleY > 0.0f ? (1.0f / L.sheetScaleY) : 1.0f;
    const float w = float(cloud.w) * invPackX * scale;
    const float h = float(cloud.h) * invPackY * scale;
    float x = float(L.hintOfferX) - w * 0.5f;
    float y = float(L.hintOfferY) - h * 0.5f;
    const float maxX = std::max(4.0f, float(canvasW) - w - 4.0f);
    const float maxY = std::max(4.0f, float(canvasH) - h - 4.0f);
    x = std::clamp(x, 4.0f, maxX);
    y = std::clamp(y, 4.0f, maxY);
    return SDL_FRect{x, y, w, h};
}

SDL_FRect BoardRenderer::soundButtonRect(const Assets& assets) const {
    const AlsLayout& L = assets.layout();
    if (assets.hasOriginalArt()) {
        Sprite s = assets.sprite("soundbutton_enabled");
        if (!s.valid) s = assets.sprite("soundbutton_disabled");
        if (s.valid) {
            const float sw = s.logicalW > 0.0f ? s.logicalW : s.src.w;
            const float sh = s.logicalH > 0.0f ? s.logicalH : s.src.h;
            return SDL_FRect{float(L.soundButtonX), float(L.soundButtonY), sw, sh};
        }
    }
    return SDL_FRect{float(L.soundButtonX), float(L.soundButtonY), 36.0f, 36.0f};
}

SDL_FRect BoardRenderer::musicButtonRect(const Assets& assets) const {
    const AlsLayout& L = assets.layout();
    if (assets.hasOriginalArt()) {
        Sprite s = assets.sprite("musicbutton_enabled");
        if (!s.valid) s = assets.sprite("musicbutton_disabled");
        if (s.valid) {
            const float sw = s.logicalW > 0.0f ? s.logicalW : s.src.w;
            const float sh = s.logicalH > 0.0f ? s.logicalH : s.src.h;
            return SDL_FRect{float(L.musicButtonX), float(L.musicButtonY), sw, sh};
        }
    }
    return SDL_FRect{float(L.musicButtonX), float(L.musicButtonY), 36.0f, 36.0f};
}
