#include "board_renderer.h"
#include "backdrop.h"
#include "procedural_assets.h"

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
        // Original TFivepBlitAnimatorFactory::CreateSimpleColoredBallBlitter
        // (0x004c4180) only selects a twocolor* sprite for the three canonical
        // pairs (1,3), (2,6), (5,4); any other pair falls back to regular[color].
        // drawPiece() composites non-canonical distinct pairs from regular[color]
        // and regular[color2] so both active colours remain visible.
        if (p.color == 1 && p.color2 == 3) return &sprites_.twoColor[0];
        if (p.color == 2 && p.color2 == 6) return &sprites_.twoColor[1];
        if (p.color == 5 && p.color2 == 4) return &sprites_.twoColor[2];
        return &sprites_.regular[std::clamp(p.color, 0, 8)];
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
    const float w = cell * scale;
    const float ox = x + (cell - w) * 0.5f;
    const float oy = y + (cell - w) * 0.5f;

    const bool isCanonicalTwoColor =
        (p.color == 1 && p.color2 == 3) ||
        (p.color == 2 && p.color2 == 6) ||
        (p.color == 5 && p.color2 == 4);
    const bool compositeTwoColor =
        p.kind == PieceKind::TwoColor && p.color != p.color2 && !isCanonicalTwoColor;

    bool rendered = false;
    if (compositeTwoColor) {
        const Sprite& s1 = sprites_.regular[std::clamp(p.color, 0, 8)];
        const Sprite& s2 = sprites_.regular[std::clamp(p.color2, 0, 8)];
        SDL_Texture* tex1 = s1.valid ? assets.textureFor(s1) : nullptr;
        SDL_Texture* tex2 = s2.valid ? assets.textureFor(s2) : nullptr;
        if (tex1 && tex2) {
            // Composite the 4 quadrants matching the shipped twocolor* layout:
            // top-left & bottom-right = color, top-right & bottom-left = color2.
            const float sw1 = s1.src.w * 0.5f;
            const float sw2 = s1.src.w - sw1;
            const float sh1 = s1.src.h * 0.5f;
            const float sh2 = s1.src.h - sh1;
            const float sw1_b = s2.src.w * 0.5f;
            const float sw2_b = s2.src.w - sw1_b;
            const float sh1_b = s2.src.h * 0.5f;
            const float sh2_b = s2.src.h - sh1_b;
            const float w1 = w * 0.5f;
            const float w2 = w - w1;
            const float h1 = w * 0.5f;
            const float h2 = w - h1;

            const SDL_FRect srcTL{s1.src.x, s1.src.y, sw1, sh1};
            const SDL_FRect srcTR{s2.src.x + sw1_b, s2.src.y, sw2_b, sh1_b};
            const SDL_FRect srcBL{s2.src.x, s2.src.y + sh1_b, sw1_b, sh2_b};
            const SDL_FRect srcBR{s1.src.x + sw1, s1.src.y + sh1, sw2, sh2};

            const SDL_FRect dstTL{ox, oy, w1, h1};
            const SDL_FRect dstTR{ox + w1, oy, w2, h1};
            const SDL_FRect dstBL{ox, oy + h1, w1, h2};
            const SDL_FRect dstBR{ox + w1, oy + h1, w2, h2};

            SDL_RenderTexture(renderer_, tex1, &srcTL, &dstTL);
            SDL_RenderTexture(renderer_, tex2, &srcTR, &dstTR);
            SDL_RenderTexture(renderer_, tex2, &srcBL, &dstBL);
            SDL_RenderTexture(renderer_, tex1, &srcBR, &dstBR);
            rendered = true;
        }
    }

    if (!rendered) {
        const Sprite* s = pieceSprite(p, animTime, reducedMotion);
        SDL_Texture* tex = (s && s->valid) ? assets.textureFor(*s) : nullptr;
        if (!s || !s->valid || !tex) {
            SDL_FRect r{x + cell * 0.12f, y + cell * 0.12f, cell * 0.76f, cell * 0.76f};
            SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer_, 200, 200, 200, 220);
            SDL_RenderFillRect(renderer_, &r);
            return;
        }
        SDL_FRect dst{ox, oy, w, w};
        SDL_RenderTexture(renderer_, tex, &s->src, &dst);
    }

    if (colorblind && scale >= 0.45f &&
        (p.kind == PieceKind::Regular || p.kind == PieceKind::TwoColor ||
         p.kind == PieceKind::Magnet)) {
        static const char* letters[9] = {"K", "B", "R", "W", "Y", "G", "O", "L", "P"};
        std::string letter;
        if (p.kind == PieceKind::TwoColor) {
            letter = std::string(letters[std::clamp(p.color, 0, 8)]) + "/" +
                     letters[std::clamp(p.color2, 0, 8)];
        } else if (p.kind == PieceKind::Magnet) {
            letter = "M";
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
                                   const BoardViewState& state, const GameView& view,
                                   int x, int y, const Piece& p) const {
    const SDL_FPoint o = view.cellOrigin(x, y);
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
    drawPiece(ui, assets, p, o.x, o.y, scale, state.animTime, state.reducedMotion, state.colorblind);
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

void BoardRenderer::drawMovePath(const Assets& assets, const GameView& view,
                                 const std::vector<Cell>& path,
                                 float animTime, bool reducedMotion) const {
    if (path.size() < 2) return;
    const float pulse = reducedMotion ? 1.0f : (0.90f + 0.10f * std::sin(animTime * 4.5f));
    const Uint8 fillAlpha = Uint8(std::clamp(40.0f * pulse, 0.0f, 255.0f));
    const Uint8 borderAlpha = Uint8(std::clamp(92.0f * pulse, 0.0f, 255.0f));
    const float u = view.cell / 36.0f;
    const float inset = std::max(1.0f, 1.0f * u);

    const Sprite high = assets.sprite("emptyhigh");
    SDL_Texture* highTex = (high.valid) ? assets.textureFor(high) : nullptr;
    for (size_t i = 1; i < path.size(); ++i) {
        const SDL_FPoint o = view.cellOrigin(path[i].x, path[i].y);
        SDL_FRect r{o.x, o.y, view.cell, view.cell};
        if (highTex) {
            SDL_RenderTexture(renderer_, highTex, &high.src, &r);
        }
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, 44, 114, 214, fillAlpha);
        SDL_RenderFillRect(renderer_, &r);

        SDL_FRect inner{r.x + inset, r.y + inset,
                        std::max(1.0f, r.w - inset * 2.0f),
                        std::max(1.0f, r.h - inset * 2.0f)};
        SDL_SetRenderDrawColor(renderer_, 38, 102, 198, borderAlpha);
        SDL_RenderRect(renderer_, &inner);
    }
}

void BoardRenderer::drawCellHighlight(const Assets& /*assets*/, const GameView& view, int x, int y,
                                      SDL_Color color, bool fill) const {
    const float u = view.cell / 36.0f;
    const float inset = std::max(1.0f, 1.0f * u);
    const SDL_FPoint o = view.cellOrigin(x, y);
    SDL_FRect r{o.x + inset, o.y + inset,
                view.cell - inset * 2.0f, view.cell - inset * 2.0f};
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

void BoardRenderer::drawSelectionGlow(const Assets& assets, const GameView& view,
                                      const BoardViewState& state) const {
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
    const float cellRatio = setCell > 0.0f ? (view.cell / setCell) : 1.0f;
    const float invPackX = L.sheetScaleX > 0.0f ? (1.0f / L.sheetScaleX) : 1.0f;
    const float invPackY = L.sheetScaleY > 0.0f ? (1.0f / L.sheetScaleY) : 1.0f;
    const float w = float(glow.w) * invPackX * cellRatio * scale;
    const float h = float(glow.h) * invPackY * cellRatio * scale;
    const SDL_FPoint c = view.cellCenter(state.selectedX, state.selectedY);
    SDL_FRect dst{c.x - w * 0.5f, c.y - h * 0.5f, w, h};
    SDL_SetTextureBlendMode(glow.tex, SDL_BLENDMODE_ADD);
    SDL_SetTextureAlphaMod(glow.tex, 255);
    SDL_RenderTexture(renderer_, glow.tex, nullptr, &dst);
}

void BoardRenderer::drawIdleGlint(const Assets& assets, const GameView& view, const Game& game) const {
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
    const float cellRatio = setCell > 0.0f ? (view.cell / setCell) : 1.0f;
    const float invPackX = L.sheetScaleX > 0.0f ? (1.0f / L.sheetScaleX) : 1.0f;
    const float invPackY = L.sheetScaleY > 0.0f ? (1.0f / L.sheetScaleY) : 1.0f;
    const float w = float(pt.w) * invPackX * cellRatio;
    const float h = float(pt.h) * invPackY * cellRatio;
    const SDL_FPoint c = view.cellCenter(glintX_, glintY_);
    const float cx = c.x + float(L.ballSfx1OffsetX) * cellRatio;
    const float cy = c.y + float(L.ballSfx1OffsetY) * cellRatio;
    SDL_FRect dst{cx - w * 0.5f, cy - h * 0.5f, w, h};

    SDL_SetTextureBlendMode(pt.tex, SDL_BLENDMODE_ADD);
    SDL_SetTextureAlphaMod(pt.tex, Uint8(std::clamp(alpha, 0.0f, 1.0f) * 255.0f));
    SDL_RenderTexture(renderer_, pt.tex, nullptr, &dst);
    SDL_SetTextureAlphaMod(pt.tex, 255);
}

void BoardRenderer::drawHud(UiDraw& ui, const Assets& assets, const Game& game,
                            const BoardViewState& state, const GameView& view) const {
    const AlsLayout& L = assets.layout();
    const bool baked = (view.kind == ViewKind::Baked);
    float rsx = 1.0f;
    float rsy = 1.0f;
    SDL_GetRenderScale(renderer_, &rsx, &rsy);
    const float rs = std::clamp(std::max(rsx, rsy), 1.0f, 4.0f);

    if (assets.isProcedural() && assets.chromeCache()) {
        ProceduralAssets::ChromeCache* cc = assets.chromeCache();
        auto spriteW = [](const Sprite& s, float fb) {
            return s.valid ? (s.logicalW > 0.0f ? s.logicalW : s.src.w) : fb;
        };
        auto spriteH = [](const Sprite& s, float fb) {
            return s.valid ? (s.logicalH > 0.0f ? s.logicalH : s.src.h) : fb;
        };
        auto drawProcCaption = [&](const char* name, ProceduralAssets::CaptionKind kind,
                                   float x, float y, float scale, float fbW, float fbH) {
            const Sprite s = assets.sprite(name);
            const float dw = spriteW(s, fbW) * scale;
            const float dh = spriteH(s, fbH) * scale;
            const int pw = std::max(8, int(std::lround(dw * rs)));
            const int ph = std::max(8, int(std::lround(dh * rs)));
            if (SDL_Texture* tex = cc->captionTexture(renderer_, kind, pw, ph)) {
                SDL_FRect dst{x, y, dw, dh};
                SDL_RenderTexture(renderer_, tex, nullptr, &dst);
            }
        };
        auto drawProcAudio = [&](ProceduralAssets::AudioIconKind kind, const SDL_FRect& dst) {
            const int pSz = std::max(12, int(std::lround(std::max(dst.w, dst.h) * rs)));
            if (SDL_Texture* tex = cc->audioButtonTexture(renderer_, kind, pSz)) {
                SDL_RenderTexture(renderer_, tex, nullptr, &dst);
            }
        };

        drawProcCaption("scorecaption0", ProceduralAssets::CaptionKind::Score,
                        view.scoreCap.x, view.scoreCap.y, view.captionScale, 156.0f, 62.0f);
        drawProcCaption("previewcaption0", ProceduralAssets::CaptionKind::NextBallsStacked,
                        view.previewCap.x, view.previewCap.y, view.captionScale, 111.0f, 84.0f);
        if (game.timeBased()) {
            drawProcCaption("timecaption0", ProceduralAssets::CaptionKind::TimeLeft,
                            view.timeCap.x, view.timeCap.y, view.captionScale, 244.0f, 58.0f);
        }
        drawProcAudio(state.sfxOn ? ProceduralAssets::AudioIconKind::SoundOn
                                  : ProceduralAssets::AudioIconKind::SoundOff,
                      view.soundBtn);
        drawProcAudio(state.musicOn ? ProceduralAssets::AudioIconKind::MusicOn
                                    : ProceduralAssets::AudioIconKind::MusicOff,
                      view.musicBtn);
    } else if (!assets.hasOriginalArt()) {
        const int lblSz = baked ? 10 : std::clamp(int(std::lround(view.cell * 0.24f)), 11, 22);
        if (baked) {
            ui.drawText("SCORE", 10.0f, 120.0f, 10, SDL_Color{220, 230, 245, 200});
            ui.drawText("NEXT", float(L.previewX), float(L.previewY - L.cell / 2) - 18.0f, 10,
                        SDL_Color{220, 230, 245, 200}, 1);
            if (game.timeBased()) {
                ui.drawText("TIME", 10.0f, 205.0f, 10, SDL_Color{220, 230, 245, 200});
            }
        } else {
            ui.drawText("SCORE", view.scoreCap.x, view.scoreCap.y, lblSz, SDL_Color{220, 230, 245, 215});
            ui.drawText("NEXT", view.previewCap.x, view.previewCap.y, lblSz, SDL_Color{220, 230, 245, 215});
            if (game.timeBased()) {
                ui.drawText("TIME", view.timeCap.x, view.timeCap.y, lblSz, SDL_Color{220, 230, 245, 215});
            }
        }
        ui.drawModernBadge(view.soundBtn, "SFX", baked ? 10 : lblSz,
                           state.sfxOn ? SDL_Color{28, 68, 118, 220} : SDL_Color{34, 40, 52, 190},
                           SDL_Color{88, 140, 200, 220},
                           state.sfxOn ? SDL_Color{235, 244, 255, 255} : SDL_Color{130, 142, 160, 220});
        ui.drawModernBadge(view.musicBtn, "MUS", baked ? 10 : lblSz,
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
        auto drawCaption = [&](const char* name, float x, float y, float scale) {
            Sprite s = assets.sprite(name);
            if (!s.valid || !assets.sheet()) return;
            SDL_FRect dst{x, y, spriteW(s) * scale, spriteH(s) * scale};
            SDL_ScaleMode prevMode = SDL_SCALEMODE_NEAREST;
            const bool needLinear = !baked && (std::abs(scale - 1.0f) > 0.001f || L.isHdPack());
            if (needLinear) {
                SDL_GetTextureScaleMode(assets.sheet(), &prevMode);
                SDL_SetTextureScaleMode(assets.sheet(), SDL_SCALEMODE_LINEAR);
            }
            SDL_RenderTexture(renderer_, assets.sheet(), &s.src, &dst);
            if (needLinear) {
                SDL_SetTextureScaleMode(assets.sheet(), prevMode);
            }
        };
        auto drawButtonSprite = [&](const char* name, const SDL_FRect& dst) {
            Sprite s = assets.sprite(name);
            if (!s.valid || !assets.sheet()) return;
            SDL_ScaleMode prevMode = SDL_SCALEMODE_NEAREST;
            const bool needLinear = !baked && (std::abs(dst.w - spriteW(s)) > 0.5f ||
                                               std::abs(dst.h - spriteH(s)) > 0.5f || L.isHdPack());
            if (needLinear) {
                SDL_GetTextureScaleMode(assets.sheet(), &prevMode);
                SDL_SetTextureScaleMode(assets.sheet(), SDL_SCALEMODE_LINEAR);
            }
            SDL_RenderTexture(renderer_, assets.sheet(), &s.src, &dst);
            if (needLinear) {
                SDL_SetTextureScaleMode(assets.sheet(), prevMode);
            }
        };

        drawCaption("scorecaption0", view.scoreCap.x, view.scoreCap.y, view.captionScale);
        drawCaption("previewcaption0", view.previewCap.x, view.previewCap.y, view.captionScale);
        if (game.timeBased()) {
            drawCaption("timecaption0", view.timeCap.x, view.timeCap.y, view.captionScale);
        }
        if (baked) {
            drawCaption(state.sfxOn ? "soundbutton_enabled" : "soundbutton_disabled",
                        view.soundBtn.x, view.soundBtn.y, 1.0f);
            drawCaption(state.musicOn ? "musicbutton_enabled" : "musicbutton_disabled",
                        view.musicBtn.x, view.musicBtn.y, 1.0f);
        } else {
            drawButtonSprite(state.sfxOn ? "soundbutton_enabled" : "soundbutton_disabled", view.soundBtn);
            drawButtonSprite(state.musicOn ? "musicbutton_enabled" : "musicbutton_disabled", view.musicBtn);
        }
    }

    char scoreBuf[32];
    std::snprintf(scoreBuf, sizeof(scoreBuf), "%d", game.score());
    const float scoreScale = view.scoreTextScale;
    ui.drawBitmapTextOutlined(
        scoreBuf,
        view.scoreNum.x - ui.bitmapWidth(scoreBuf, scoreScale) * 0.5f,
        view.scoreNum.y - ui.bitmapHeight(scoreBuf, scoreScale) * 0.5f,
        scoreScale, SDL_Color{255, 255, 255, 255}, SDL_Color{255, 255, 255, 220});

    if (state.comboDisplay > 1) {
        const float t = std::clamp(state.comboIn, 0.0f, 1.0f);
        const float c1 = 1.70158f;
        const float c3 = c1 + 1.0f;
        const float uEase = t - 1.0f;
        const float ease = state.reducedMotion ? 1.0f : (1.0f + c3 * uEase * uEase * uEase + c1 * uEase * uEase);
        const float out = 1.0f - std::clamp(state.comboOut, 0.0f, 1.0f);
        const float baseScale = view.comboBaseScale;
        const float scale = baseScale * (0.55f + 0.45f * ease) * (0.85f + 0.15f * out);
        const float alpha = (state.reducedMotion ? 1.0f : std::min(1.0f, t * 2.5f)) * out;
        const std::string combo = "x" + std::to_string(state.comboDisplay);
        const float w = ui.bitmapWidth(combo, scale);
        const float x = view.comboPos.x - w * 0.5f;
        const float y = view.comboPos.y + (1.0f - ease) * (view.cell * 0.20f);
        const Uint8 a = Uint8(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
        if (a > 0) {
            ui.drawBitmapText(combo, x + 2.0f, y + 2.0f, scale,
                              SDL_Color{0, 0, 0, Uint8(int(a) * 3 / 5)});
            ui.drawBitmapText(combo, x, y, scale, SDL_Color{255, 225, 120, a});
        }
    }

    if (game.timeBased()) {
        if (baked && assets.hasOriginalArt() && assets.sheet()) {
            Sprite bw = assets.sprite("timebewell");
            if (!bw.valid) {
                bw.logicalW = 281.0f;
                bw.logicalH = 103.0f;
                bw.src = SDL_FRect{19.0f * L.sheetScaleX, 257.0f * L.sheetScaleY,
                                   281.0f * L.sheetScaleX, 103.0f * L.sheetScaleY};
                bw.valid = true;
                bw.sheet = SpriteSheet::Background;
            }
            const float bwScale = (L.timeBewellScale > 0.0f) ? L.timeBewellScale : 1.0f;
            SDL_ScaleMode prevMode = SDL_SCALEMODE_NEAREST;
            const bool scaled = std::abs(bwScale - 1.0f) > 0.001f || L.isHdPack();
            if (scaled) {
                SDL_GetTextureScaleMode(assets.sheet(), &prevMode);
                SDL_SetTextureScaleMode(assets.sheet(), SDL_SCALEMODE_LINEAR);
            }
            SDL_RenderTexture(renderer_, assets.sheet(), &bw.src, &view.timePlate);
            if (scaled) {
                SDL_SetTextureScaleMode(assets.sheet(), prevMode);
            }
        }
        const int t = std::max(0, game.timeLeft());
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d:%02d", t / 60, t % 60);
        const SDL_Color c = t <= 10 ? SDL_Color{255, 90, 80, 255} : SDL_Color{255, 255, 255, 255};
        ui.drawBitmapTextOutlined(
            buf,
            view.timeNum.x - ui.bitmapWidth(buf, scoreScale) * 0.5f,
            view.timeNum.y - ui.bitmapHeight(buf, scoreScale) * 0.5f,
            scoreScale, c, SDL_Color{255, 255, 255, 220});
    }

    const auto& preview = game.preview();
    const int shownPreview = std::min(int(preview.size()), L.maxPreview);
    for (int i = 0; i < shownPreview; ++i) {
        float px = 0.0f;
        float py = 0.0f;
        if (baked) {
            px = float(L.previewX - L.cell / 2);
            py = float(L.previewY - L.cell / 2 + i * (L.cell + L.previewGap));
        } else {
            const float cx = view.previewVertical
                                 ? view.previewOrigin.x
                                 : (view.previewOrigin.x + float(i) * view.previewStep);
            const float cy = view.previewVertical
                                 ? (view.previewOrigin.y + float(i) * view.previewStep)
                                 : view.previewOrigin.y;
            px = cx - view.cell * 0.5f;
            py = cy - view.cell * 0.5f;
        }
        drawPiece(ui, assets, preview[i], px, py, view.previewBallScale, state.animTime,
                  state.reducedMotion, state.colorblind);
    }

    if (state.showTouchControls) {
        const int btnFont = std::clamp(int(std::lround(view.cell * 0.28f)), 11, 26);
        auto drawTouchBtn = [&](const SDL_FRect& r, const std::string& label,
                                bool pressed, bool primary, bool disabled) {
            if (r.w <= 0.0f || r.h <= 0.0f) return;
            if (assets.isProcedural() && assets.chromeCache()) {
                using PK = ProceduralAssets::PanelKind;
                const PK kind = disabled ? PK::ButtonDisabled
                              : (pressed ? PK::ButtonPressed
                              : (primary ? PK::ButtonPrimary : PK::ButtonNormal));
                const int pw = std::max(8, int(std::lround(r.w * rs)));
                const int ph = std::max(8, int(std::lround(r.h * rs)));
                const float rad = std::clamp(11.0f * (view.cell / 80.0f) * rs, 3.0f, float(ph) * 0.45f);
                if (SDL_Texture* tex = assets.chromeCache()->panelTexture(renderer_, kind, pw, ph, rad)) {
                    SDL_RenderTexture(renderer_, tex, nullptr, &r);
                }
                const SDL_Color txtCol = disabled
                    ? SDL_Color{178, 194, 214, 210}
                    : SDL_Color{245, 250, 255, 255};
                const float lh = ui.lineHeight(btnFont);
                const float ty = r.y + (r.h - lh) * 0.5f + (pressed ? 1.0f : 0.0f);
                ui.drawTextShadow(label, r.x + r.w * 0.5f, ty, btnFont, txtCol, 1);
            } else {
                ui.drawModernButton(r, label, btnFont, pressed, primary, false, disabled);
            }
        };
        drawTouchBtn(view.undoBtn, "Undo (" + std::to_string(game.undoLeft()) + ")",
                     state.pressedTouchBtn == 0, false, !game.canUndo());
        drawTouchBtn(view.newBtn, "New", state.pressedTouchBtn == 1, false, false);
        drawTouchBtn(view.menuBtn, "Menu", state.pressedTouchBtn == 2, true, false);
    }
}

void BoardRenderer::render(UiDraw& ui, const Assets& assets, const Game& game,
                           const BoardViewState& state, const GameView& view) {
    if (!renderer_) return;
    const AlsLayout& L = assets.layout();
    particleSteps_ = std::max(1, L.particleSteps);

    if (view.kind == ViewKind::Baked) {
        if (assets.isProcedural()) {
            Backdrop::draw(renderer_, assets, view, game.timeBased());
        } else if (assets.background()) {
            SDL_FRect dst{0.0f, 0.0f, float(view.canvasW), float(view.canvasH)};
            SDL_RenderTexture(renderer_, assets.background(), nullptr, &dst);
        } else {
            ui.drawGradientRect(0.0f, 0.0f, float(view.canvasW), float(view.canvasH),
                                SDL_Color{20, 28, 44, 255}, SDL_Color{10, 14, 24, 255});
        }
    } else {
        Backdrop::draw(renderer_, assets, view, game.timeBased());
    }

    const Sprite& empty = sprites_.empty;
    SDL_Texture* emptyTex = (empty.valid) ? assets.textureFor(empty) : nullptr;
    for (int y = 0; y < Game::N; ++y) {
        for (int x = 0; x < Game::N; ++x) {
            const SDL_FPoint o = view.cellOrigin(x, y);
            SDL_FRect r{o.x, o.y, view.cell, view.cell};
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
            drawMovePath(assets, view, path, state.animTime, state.reducedMotion);
            pathDrawn = true;
        } else {
            drawCellHighlight(assets, view, state.hoverX, state.hoverY,
                              SDL_Color{255, 90, 90, 180}, false);
            hoveredUnreachable = true;
        }
    }

    const bool haveGlowTex = assets.glowTexture().tex != nullptr;
    if (hasSelection && haveGlowTex && L.selectionGlowBelow) {
        drawSelectionGlow(assets, view, state);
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
            drawBoardPiece(ui, assets, game, state, view, x, y, p);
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
            const float px = view.boardRect.x + cx * view.cell;
            const float py = view.boardRect.y + cy * view.cell -
                             std::sin(f * kPi) * (view.cell / 36.0f * 1.2f);
            drawPiece(ui, assets, m.piece, px, py, 1.0f, state.animTime,
                      state.reducedMotion, state.colorblind);
        } else {
            float t = std::min(1.0f, m.t / std::max(0.001f, m.duration));
            t = 1.0f - (1.0f - t) * (1.0f - t);
            const float px = view.boardRect.x + (float(m.fx) + float(m.tx - m.fx) * t) * view.cell;
            const float py = view.boardRect.y + (float(m.fy) + float(m.ty - m.fy) * t) * view.cell;
            drawPiece(ui, assets, m.piece, px, py, 1.0f, state.animTime,
                      state.reducedMotion, state.colorblind);
        }
    }

    for (const PropellerPush& b : game.propellerPushes()) {
        const float u = std::clamp(b.t / std::max(0.001f, b.duration), 0.0f, 1.0f);
        const float cx = float(b.fromX) + float(b.toX - b.fromX) * u;
        const float cy = float(b.fromY) + float(b.toY - b.fromY) * u;
        drawPiece(ui, assets, b.piece, view.boardRect.x + cx * view.cell,
                  view.boardRect.y + cy * view.cell, 1.0f, state.animTime,
                  state.reducedMotion, state.colorblind);
    }

    for (const Dissolve& d : game.dissolves()) {
        const float u = std::clamp(d.t / 0.73f, 0.0f, 1.0f);
        const SDL_FPoint o = view.cellOrigin(d.x, d.y);
        drawPiece(ui, assets, d.piece, o.x, o.y, 1.0f - u, state.animTime,
                  state.reducedMotion, state.colorblind);
    }

    if (hasSelection) {
        if (haveGlowTex && !L.selectionGlowBelow) {
            drawSelectionGlow(assets, view, state);
        } else if (!haveGlowTex) {
            drawCellHighlight(assets, view, state.selectedX, state.selectedY,
                              SDL_Color{255, 230, 120, 45}, true);
        }
    }

    drawIdleGlint(assets, view, game);

    if (!game.explosions().empty() && assets.ballAtlas()) {
        for (const Explosion& e : game.explosions()) {
            const int frame = std::clamp(int(e.t / 0.64f * 14.0f), 0, 13);
            const Sprite& s = sprites_.explosion[frame];
            SDL_Texture* tex = (s.valid) ? assets.textureFor(s) : nullptr;
            if (!tex) continue;
            const SDL_FPoint o = view.cellOrigin(e.x, e.y);
            SDL_FRect dst{o.x, o.y, view.cell, view.cell};
            SDL_RenderTexture(renderer_, tex, &s.src, &dst);
        }
    }

    // Original: TFivepGame::ResolveDissolveAndScore @ 0x004a2a7c
    // Floating combofont text rises by 0.5 * cellH over 2.005s via 0.5*(1 - cos(pi*u))
    // while glitzern2 sparkles over the destination cell for the first ~1.10s.
    for (const ScorePopup& p : game.scorePopups()) {
        const SDL_FPoint c = view.cellCenter(p.x, p.y);
        if (p.t < 1.10f) {
            drawDissolveSparkle(assets, c.x, c.y, std::clamp(p.t / 1.10f, 0.0f, 1.0f));
        }
        const float u = std::clamp(p.t / 2.005f, 0.0f, 1.0f);
        const float alpha = u < 0.80f ? 1.0f : std::clamp((1.0f - u) / 0.20f, 0.0f, 1.0f);
        const float ease = state.reducedMotion ? 0.0f : 0.5f * (1.0f - std::cos(u * 3.14159265f));
        const float floatY = -0.5f * view.cell * ease;
        const std::string text = (p.combo > 1)
            ? (std::to_string(p.basePoints) + "x" + std::to_string(p.combo))
            : std::to_string(p.basePoints > 0 ? p.basePoints : p.points);
        const float scale = 0.92f;
        const float w = ui.bitmapWidth(text, scale);
        const float h = ui.bitmapHeight(text, scale);
        const Uint8 a = Uint8(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
        if (a > 0) {
            ui.drawBitmapTextOutlined(text, c.x - w * 0.5f, c.y - h * 0.5f + floatY, scale,
                                      SDL_Color{255, 255, 255, a},
                                      SDL_Color{255, 255, 255, Uint8(int(a) * 220 / 255)});
        }
    }

    if (hoverValid && !(state.hoverX == state.selectedX && state.hoverY == state.selectedY) &&
        !hoveredUnreachable && !pathDrawn) {
        drawCellHighlight(assets, view, state.hoverX, state.hoverY,
                          SDL_Color{150, 200, 255, 35}, true);
    }

    drawHud(ui, assets, game, state, view);

    const Sprite& title = sprites_.title;
    if (assets.isProcedural() && assets.chromeCache()) {
        float rsx = 1.0f;
        float rsy = 1.0f;
        SDL_GetRenderScale(renderer_, &rsx, &rsy);
        const float rs = std::clamp(std::max(rsx, rsy), 1.0f, 4.0f);
        const float k = view.cell / 80.0f;
        const bool useInline = (view.kind == ViewKind::Portrait) &&
                               (view.menuBtn.x - view.titlePos.x - 130.0f * k > 230.0f * k);
        SDL_FRect dst{};
        ProceduralAssets::CaptionKind capKind = ProceduralAssets::CaptionKind::TitleStacked;
        if (useInline) {
            capKind = ProceduralAssets::CaptionKind::TitleInline;
            const float maxW = std::max(180.0f * k, view.menuBtn.x - view.titlePos.x - 136.0f * k);
            const float maxH = std::max(44.0f * k, view.menuBtn.h * 0.88f);
            float baseW = 416.0f, baseH = 74.0f;
            ProceduralAssets::ChromeCache::captionAspectSize(capKind, baseW, baseH);
            const float s = std::min(maxW / baseW, maxH / baseH);
            const float tw = baseW * s;
            const float th = baseH * s;
            const float ty = view.menuBtn.y + (view.menuBtn.h - th) * 0.5f;
            dst = SDL_FRect{view.titlePos.x, ty, tw, th};
        } else {
            const float tw = (title.valid && title.logicalW > 0.0f ? title.logicalW : 287.0f) * view.titleScale;
            const float th = (title.valid && title.logicalH > 0.0f ? title.logicalH : 170.0f) * view.titleScale;
            dst = SDL_FRect{view.titlePos.x, view.titlePos.y, tw, th};
        }
        const int pw = std::max(16, int(std::lround(dst.w * rs)));
        const int ph = std::max(12, int(std::lround(dst.h * rs)));
        if (SDL_Texture* tex = assets.chromeCache()->captionTexture(renderer_, capKind, pw, ph)) {
            SDL_RenderTexture(renderer_, tex, nullptr, &dst);
        }
    } else if (title.valid && assets.titleTexture()) {
        const float tw = (title.logicalW > 0.0f ? title.logicalW : title.src.w) * view.titleScale;
        const float th = (title.logicalH > 0.0f ? title.logicalH : title.src.h) * view.titleScale;
        SDL_FRect dst{view.titlePos.x, view.titlePos.y, tw, th};
        SDL_ScaleMode prevMode = SDL_SCALEMODE_NEAREST;
        const bool needLinear = (view.kind != ViewKind::Baked) &&
                                (std::abs(view.titleScale - 1.0f) > 0.001f || L.isHdPack());
        if (needLinear) {
            SDL_GetTextureScaleMode(assets.titleTexture(), &prevMode);
            SDL_SetTextureScaleMode(assets.titleTexture(), SDL_SCALEMODE_LINEAR);
        }
        SDL_RenderTexture(renderer_, assets.titleTexture(), &title.src, &dst);
        if (needLinear) {
            SDL_SetTextureScaleMode(assets.titleTexture(), prevMode);
        }
    } else if (!assets.hasOriginalArt()) {
        const int tSz = (view.kind == ViewKind::Baked)
                            ? 24
                            : std::clamp(int(std::lround(view.cell * 0.42f * view.titleScale)), 14, 34);
        ui.drawTextShadow("ARCADE LINES", view.titlePos.x + 6.0f, view.titlePos.y + 6.0f,
                          tSz, SDL_Color{235, 245, 255, 255});
    }

    // Hint Cloud (bluestar_cloud.tga, 0x004a3d44).
    if (state.hasHintOffer && assets.cloudTexture().tex) {
        const SDL_FRect dst = hintCloudRect(assets, view, state.hintCloudProgress,
                                            state.hintCloudIdleTime, state.reducedMotion);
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

bool BoardRenderer::cellAt(const GameView& view, float canvasX, float canvasY, int& cx, int& cy) const {
    return view.cellAt(canvasX, canvasY, cx, cy);
}

SDL_FRect BoardRenderer::hintCloudRect(const Assets& assets, const GameView& view,
                                       float hintCloudProgress, float hintCloudIdleTime,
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
    float x = view.hintCloud.x - w * 0.5f;
    float y = view.hintCloud.y - h * 0.5f;
    const float maxX = std::max(4.0f, float(view.canvasW) - w - 4.0f);
    const float maxY = std::max(4.0f, float(view.canvasH) - h - 4.0f);
    x = std::clamp(x, 4.0f, maxX);
    y = std::clamp(y, 4.0f, maxY);
    return SDL_FRect{x, y, w, h};
}

SDL_FRect BoardRenderer::soundButtonRect(const GameView& view) const {
    return view.soundBtn;
}

SDL_FRect BoardRenderer::musicButtonRect(const GameView& view) const {
    return view.musicBtn;
}
