#include "game_view.h"

#include "game.h"

#include <algorithm>
#include <cmath>

bool GameView::cellAt(float cx, float cy, int& x, int& y) const {
    if (cell <= 0.0f) return false;
    if (cx < boardRect.x || cy < boardRect.y) return false;
    const int gx = int((cx - boardRect.x) / cell);
    const int gy = int((cy - boardRect.y) / cell);
    if (gx < 0 || gy < 0 || gx >= Game::N || gy >= Game::N) return false;
    x = gx;
    y = gy;
    return true;
}

namespace {

GameView makeBakedView(const AlsLayout& L, bool timeBased, const ViewInputs& in) {
    GameView v;
    v.kind = ViewKind::Baked;
    v.canvasW = std::max(1, L.backgroundW);
    v.canvasH = std::max(1, L.backgroundH);
    v.cell = float(std::max(1, L.cell));
    const float boardSide = float(Game::N) * v.cell;
    v.boardRect = SDL_FRect{float(L.boardX), float(L.boardY), boardSide, boardSide};

    const float bwScale = (L.timeBewellScale > 0.0f) ? L.timeBewellScale : 1.0f;
    v.bezelDst = SDL_FRect{
        v.boardRect.x - 10.0f * bwScale,
        v.boardRect.y - 11.0f * bwScale,
        boardSide + 20.0f * bwScale,
        boardSide + 20.0f * bwScale
    };
    v.scorePlate = SDL_FRect{
        std::round(26.0f * bwScale),
        std::round(266.0f * bwScale),
        std::round(264.0f * bwScale),
        std::round(83.0f * bwScale)
    };
    v.previewPlate = SDL_FRect{
        std::round(1099.0f * bwScale),
        std::round(132.0f * bwScale),
        std::round(132.0f * bwScale),
        std::round(708.0f * bwScale)
    };

    v.scoreNum = SDL_FPoint{float(L.scoreX), float(L.scoreY)};
    v.timeNum = SDL_FPoint{float(L.timeX), float(L.timeY)};
    v.scoreTextScale = 0.92f;
    v.scoreCap = SDL_FPoint{float(L.scoreCaptionX), float(L.scoreCaptionY)};
    v.timeCap = SDL_FPoint{float(L.timeCaptionX), float(L.timeCaptionY)};
    v.previewCap = SDL_FPoint{float(L.previewCaptionX), float(L.previewCaptionY)};
    v.captionScale = 1.0f;

    v.timePlate = SDL_FRect{float(L.timeBewellX), float(L.timeBewellY),
                            std::round(281.0f * bwScale), std::round(103.0f * bwScale)};

    v.titlePos = SDL_FPoint{float(L.titleX), float(L.titleY)};
    v.titleScale = 1.0f;

    v.previewOrigin = SDL_FPoint{float(L.previewX), float(L.previewY)};
    v.previewVertical = true;
    v.previewStep = v.cell + float(L.previewGap);
    v.previewBallScale = 1.0f;

    v.comboBaseScale = timeBased ? 0.84f : 1.0f;
    v.comboPos = SDL_FPoint{
        float(L.scoreX),
        timeBased ? (float(L.timeBewellY) + std::round(103.0f * bwScale) + 6.0f)
                  : (float(L.scoreY) + v.cell * 0.45f)
    };

    v.soundBtn = SDL_FRect{float(L.soundButtonX), float(L.soundButtonY),
                           in.soundBtnW, in.soundBtnH};
    v.musicBtn = SDL_FRect{float(L.musicButtonX), float(L.musicButtonY),
                           in.musicBtnW, in.musicBtnH};
    v.hintCloud = SDL_FPoint{float(L.hintOfferX), float(L.hintOfferY)};
    return v;
}

GameView makeWideLandscapeView(const AlsLayout& L, bool timeBased, const ViewInputs& in) {
    GameView v;
    v.kind = ViewKind::WideLandscape;
    v.cell = float(std::max(1, L.cell));
    const float k = v.cell / 80.0f;
    const float boardSide = float(Game::N) * v.cell;
    const float bezelLeft = 10.0f * k;
    const float bezelTop = 11.0f * k;
    const float bezelRight = 10.0f * k;
    const float bezelBottom = 9.0f * k;
    const float bezelW = boardSide + bezelLeft + bezelRight;
    const float bezelH = boardSide + bezelTop + bezelBottom;

    const float sw = std::max(1.0f, in.screenW);
    const float sh = std::max(1.0f, in.screenH);
    const float asp = std::max(1.0f, sw / sh);

    const float baseW = std::max(float(L.backgroundW), 1273.0f * k);
    const float baseH = std::max(float(L.backgroundH), 890.0f * k);

    float cw = baseW;
    float ch = baseH;
    if (asp >= baseW / baseH) {
        ch = baseH;
        cw = std::round(ch * asp);
    } else {
        cw = baseW;
        ch = std::round(cw / asp);
    }

    // Refine canvas size so safe insets, bezel, and >=48dp touch controls all fit.
    float scale = 1.0f;
    float inL = 0.0f, inT = 0.0f, inR = 0.0f, inB = 0.0f;
    float minTouch = 48.0f * k;
    float leftColW = 280.0f * k;
    float rightColW = 148.0f * k;
    const float colGap = 18.0f * k;

    for (int pass = 0; pass < 3; ++pass) {
        scale = std::max(0.05f, std::min(sw / cw, sh / ch));
        inL = in.insets.left / scale;
        inT = in.insets.top / scale;
        inR = in.insets.right / scale;
        inB = in.insets.bottom / scale;
        minTouch = std::max(48.0f * std::max(1.0f, in.dp) / scale, 60.0f * k);

        leftColW = std::max(276.0f * k, minTouch * 2.0f + 16.0f * k);
        rightColW = std::max(144.0f * k, minTouch + 12.0f * k);

        const float padL = inL + 18.0f * k;
        const float padR = inR + 18.0f * k;
        const float padT = inT + 14.0f * k;
        const float padB = inB + 14.0f * k;

        const float minW = padL + leftColW + colGap + bezelW + colGap + rightColW + padR;
        const float minH = padT + std::max(bezelH, 820.0f * k) + padB;

        const float nextW = std::max(cw, minW);
        const float nextH = std::max(ch, minH);
        if (nextW <= cw + 0.5f && nextH <= ch + 0.5f) break;

        if (nextW / nextH >= asp) {
            cw = std::ceil(nextW);
            ch = std::round(cw / asp);
        } else {
            ch = std::ceil(nextH);
            cw = std::round(ch * asp);
        }
    }

    scale = std::max(0.05f, std::min(sw / cw, sh / ch));
    inL = in.insets.left / scale;
    inT = in.insets.top / scale;
    inR = in.insets.right / scale;
    inB = in.insets.bottom / scale;
    minTouch = std::max(48.0f * std::max(1.0f, in.dp) / scale, 60.0f * k);

    v.canvasW = std::max(1, int(std::lround(cw)));
    v.canvasH = std::max(1, int(std::lround(ch)));

    const float padL = inL + 18.0f * k;
    const float padR = inR + 18.0f * k;
    const float padT = inT + 14.0f * k;
    const float padB = inB + 14.0f * k;

    const float midLeft = padL + leftColW + colGap;
    const float midRight = float(v.canvasW) - padR - rightColW - colGap;
    const float bezelX = std::round(midLeft + std::max(0.0f, (midRight - midLeft - bezelW) * 0.5f));
    const float availH = std::max(bezelH, float(v.canvasH) - padT - padB);
    const float bezelY = std::round(padT + (availH - bezelH) * 0.5f);

    v.bezelDst = SDL_FRect{bezelX, bezelY, bezelW, bezelH};
    v.boardRect = SDL_FRect{bezelX + bezelLeft, bezelY + bezelTop, boardSide, boardSide};

    // Left column: title, score, optional time, touch action buttons, sound/music.
    const float lx = padL;
    const float lw = std::max(270.0f * k, bezelX - colGap - lx);
    v.titleScale = std::clamp(lw / 305.0f, 0.52f, 0.96f);
    v.titlePos = SDL_FPoint{lx, padT};
    const float titleBottom = padT + 170.0f * v.titleScale;

    const float plateW = std::min(266.0f * k, lw);
    const float plateH = 84.0f * k;
    const float plateX = std::round(lx + (lw - plateW) * 0.5f);
    const float capScale = std::clamp(lw / 290.0f, 0.65f, 0.95f);
    v.captionScale = capScale;
    v.scoreTextScale = 0.90f;

    const float ctrlH = std::max(58.0f * k, minTouch);
    const float audioBtnS = std::max(85.0f * k, minTouch);
    const float audioGap = std::max(16.0f * k, (lw - audioBtnS * 2.0f) * 0.35f);
    const float audioY = std::round(float(v.canvasH) - padB - audioBtnS);
    const float audioStartX = std::round(lx + (lw - (audioBtnS * 2.0f + audioGap)) * 0.5f);
    v.soundBtn = SDL_FRect{audioStartX, audioY, audioBtnS, audioBtnS};
    v.musicBtn = SDL_FRect{audioStartX + audioBtnS + audioGap, audioY, audioBtnS, audioBtnS};

    const float actionGap = 12.0f * k;
    const float actionW = std::floor((plateW - actionGap) * 0.5f);
    const float actionY = std::round(audioY - 14.0f * k - ctrlH);
    v.undoBtn = SDL_FRect{plateX, actionY, actionW, ctrlH};
    v.newBtn = SDL_FRect{plateX + actionW + actionGap, actionY, actionW, ctrlH};

    const float scoreCapH = 62.0f * capScale;
    const float timeCapH = 58.0f * capScale;
    float curY = titleBottom + 14.0f * k;
    v.scoreCap = SDL_FPoint{plateX + 8.0f * k, curY};
    curY += scoreCapH + 4.0f * k;
    v.scorePlate = SDL_FRect{plateX, curY, plateW, plateH};
    v.scoreNum = SDL_FPoint{plateX + plateW * 0.5f, curY + plateH * 0.5f};
    curY += plateH + 14.0f * k;

    if (timeBased) {
        v.timeCap = SDL_FPoint{plateX + 4.0f * k, curY};
        curY += timeCapH + 4.0f * k;
        v.timePlate = SDL_FRect{plateX, curY, plateW, plateH};
        v.timeNum = SDL_FPoint{plateX + plateW * 0.5f, curY + plateH * 0.5f};
        curY += plateH + 8.0f * k;
    }
    v.comboBaseScale = timeBased ? 0.80f : 0.96f;
    v.comboPos = SDL_FPoint{plateX + plateW * 0.5f,
                            std::min(curY, actionY - 56.0f * k)};

    // Right column: Menu button, Next Balls caption, vertical preview plate.
    const float rx = bezelX + bezelW + colGap;
    const float rw = std::max(rightColW, float(v.canvasW) - padR - rx);
    const float menuW = std::max(122.0f * k, std::min(rw, std::max(132.0f * k, minTouch * 1.4f)));
    const float menuH = std::max(60.0f * k, minTouch);
    v.menuBtn = SDL_FRect{std::round(rx + (rw - menuW) * 0.5f), padT, menuW, menuH};

    const float prevCapW = 111.0f * capScale;
    const float prevCapH = 84.0f * capScale;
    const float prevCapY = v.menuBtn.y + v.menuBtn.h + 14.0f * k;
    v.previewCap = SDL_FPoint{std::round(rx + (rw - prevCapW) * 0.5f), prevCapY};

    const float prevPlateY = std::round(prevCapY + prevCapH + 8.0f * k);
    const float prevPlateW = std::min(rw, 134.0f * k);
    const float prevPlateH = std::max(220.0f * k, float(v.canvasH) - padB - prevPlateY);
    const float prevPlateX = std::round(rx + (rw - prevPlateW) * 0.5f);
    v.previewPlate = SDL_FRect{prevPlateX, prevPlateY, prevPlateW, prevPlateH};

    const int nPrev = std::max(1, L.maxPreview);
    const float innerH = std::max(60.0f * k, prevPlateH - 22.0f * k);
    const float pitchFit = innerH / float(nPrev);
    v.previewBallScale = std::clamp((pitchFit - 6.0f * k) / v.cell, 0.55f, 1.0f);
    const float ballSz = v.cell * v.previewBallScale;
    const float gapY = (nPrev > 1)
                           ? std::clamp((innerH - float(nPrev) * ballSz) / float(nPrev - 1),
                                        2.0f * k, 10.0f * k)
                           : 0.0f;
    v.previewStep = ballSz + gapY;
    const float totalBallsH = float(nPrev) * ballSz + float(std::max(0, nPrev - 1)) * gapY;
    v.previewVertical = true;
    v.previewOrigin = SDL_FPoint{
        prevPlateX + prevPlateW * 0.5f,
        prevPlateY + (prevPlateH - totalBallsH) * 0.5f + ballSz * 0.5f
    };

    const float cloudY = std::max(padT + 26.0f * k, bezelY - 24.0f * k);
    v.hintCloud = SDL_FPoint{v.boardRect.x + v.boardRect.w - 48.0f * k, cloudY};
    return v;
}

GameView makePortraitView(const AlsLayout& L, bool timeBased, const ViewInputs& in) {
    GameView v;
    v.kind = ViewKind::Portrait;
    v.cell = float(std::max(1, L.cell));
    const float k = v.cell / 80.0f;
    const float boardSide = float(Game::N) * v.cell;
    const float bezelLeft = 10.0f * k;
    const float bezelTop = 11.0f * k;
    const float bezelRight = 10.0f * k;
    const float bezelBottom = 9.0f * k;
    const float bezelW = boardSide + bezelLeft + bezelRight;
    const float bezelH = boardSide + bezelTop + bezelBottom;

    const float sw = std::max(1.0f, in.screenW);
    const float sh = std::max(1.0f, in.screenH);
    const float asp = std::clamp(sw / sh, 0.25f, 0.999f);

    float cw = std::round(800.0f * k);
    float ch = std::round(cw / asp);

    float scale = 1.0f;
    float inL = 0.0f, inT = 0.0f, inR = 0.0f, inB = 0.0f;
    float minTouch = 48.0f * k;
    float rowAH = 98.0f * k;
    const float rowBH = 120.0f * k;
    const float rowCH = 96.0f * k;
    float rowEH = 96.0f * k;
    const float minGap = 12.0f * k;

    for (int pass = 0; pass < 3; ++pass) {
        scale = std::max(0.05f, std::min(sw / cw, sh / ch));
        inL = in.insets.left / scale;
        inT = in.insets.top / scale;
        inR = in.insets.right / scale;
        inB = in.insets.bottom / scale;
        minTouch = std::max(48.0f * std::max(1.0f, in.dp) / scale, 60.0f * k);

        rowAH = std::max(96.0f * k, minTouch + 12.0f * k);
        rowEH = std::max(96.0f * k, minTouch + 12.0f * k);

        const float padL = inL + 22.0f * k;
        const float padR = inR + 22.0f * k;
        const float padT = inT + 12.0f * k;
        const float padB = inB + 14.0f * k;

        const float minW = bezelW + padL + padR;
        const float minH = padT + rowAH + rowBH + rowCH + bezelH + rowEH + 4.0f * minGap + padB;

        const float nextW = std::max(cw, minW);
        const float nextH = std::max(ch, minH);
        if (nextW <= cw + 0.5f && nextH <= ch + 0.5f) break;

        if (nextW / nextH >= asp) {
            cw = std::ceil(nextW);
            ch = std::round(cw / asp);
        } else {
            ch = std::ceil(nextH);
            cw = std::round(ch * asp);
        }
    }

    scale = std::max(0.05f, std::min(sw / cw, sh / ch));
    inL = in.insets.left / scale;
    inT = in.insets.top / scale;
    inR = in.insets.right / scale;
    inB = in.insets.bottom / scale;
    minTouch = std::max(48.0f * std::max(1.0f, in.dp) / scale, 60.0f * k);

    v.canvasW = std::max(1, int(std::lround(cw)));
    v.canvasH = std::max(1, int(std::lround(ch)));

    const float padL = inL + 22.0f * k;
    const float padR = inR + 22.0f * k;
    const float padT = inT + 12.0f * k;
    const float padB = inB + 14.0f * k;

    const float minContentH = rowAH + rowBH + rowCH + bezelH + rowEH + 4.0f * minGap;
    const float availH = std::max(minContentH, float(v.canvasH) - padT - padB);
    const float slack = availH - minContentH;
    const float extraPerGap = std::min(22.0f * k, slack / 6.0f);
    const float gap = minGap + extraPerGap;
    const float rem = std::max(0.0f, slack - extraPerGap * 4.0f);

    const float yA = std::round(padT + rem * 0.35f);
    const float yB = std::round(yA + rowAH + gap);
    const float yC = std::round(yB + rowBH + gap);
    const float yD = std::round(yC + rowCH + gap);
    const float yE = std::round(yD + bezelH + gap);

    const float safeLeft = padL;
    const float safeRight = float(v.canvasW) - padR;
    const float bezelX = std::round(safeLeft + (safeRight - safeLeft - bezelW) * 0.5f);
    const float contentX = bezelX;
    const float contentW = bezelW;

    // Row A: Title + Hint Cloud + Menu button.
    const float menuW = std::max(134.0f * k, minTouch * 1.45f);
    const float menuH = std::max(64.0f * k, minTouch);
    v.menuBtn = SDL_FRect{contentX + contentW - menuW,
                          std::round(yA + (rowAH - menuH) * 0.5f),
                          menuW, menuH};
    const float titleMaxW = std::max(110.0f * k, v.menuBtn.x - contentX - 24.0f * k);
    v.titleScale = std::clamp(std::min(titleMaxW / 287.0f, rowAH / 170.0f), 0.42f, 0.58f);
    const float titleH = 170.0f * v.titleScale;
    v.titlePos = SDL_FPoint{contentX, std::round(yA + (rowAH - titleH) * 0.5f)};
    v.hintCloud = SDL_FPoint{v.menuBtn.x - 66.0f * k, yA + rowAH * 0.5f};

    // Row B: Score & optional Time plates.
    v.captionScale = 0.60f;
    v.scoreTextScale = 0.88f;
    const float capH = 38.0f * k;
    const float plateH = rowBH - capH;
    if (timeBased) {
        const float colGap = 20.0f * k;
        const float plateW = std::min(310.0f * k, std::floor((contentW - colGap) * 0.5f));
        const float pairW = plateW * 2.0f + colGap;
        const float sx = std::round(contentX + (contentW - pairW) * 0.5f);
        const float tx = sx + plateW + colGap;
        v.scoreCap = SDL_FPoint{sx + 6.0f * k, yB};
        v.scorePlate = SDL_FRect{sx, yB + capH, plateW, plateH};
        v.scoreNum = SDL_FPoint{sx + plateW * 0.5f, v.scorePlate.y + plateH * 0.5f};

        v.timeCap = SDL_FPoint{tx + 6.0f * k, yB};
        v.timePlate = SDL_FRect{tx, yB + capH, plateW, plateH};
        v.timeNum = SDL_FPoint{tx + plateW * 0.5f, v.timePlate.y + plateH * 0.5f};

        v.comboBaseScale = 0.72f;
        v.comboPos = SDL_FPoint{contentX + contentW * 0.5f, yB + 2.0f * k};
    } else {
        const float plateW = std::min(320.0f * k, contentW * 0.52f);
        const float sx = std::round(contentX + (contentW - plateW) * 0.5f);
        v.scoreCap = SDL_FPoint{sx + (plateW - 156.0f * v.captionScale) * 0.5f, yB};
        v.scorePlate = SDL_FRect{sx, yB + capH, plateW, plateH};
        v.scoreNum = SDL_FPoint{sx + plateW * 0.5f, v.scorePlate.y + plateH * 0.5f};

        v.comboBaseScale = 0.90f;
        v.comboPos = SDL_FPoint{sx + plateW + (contentX + contentW - (sx + plateW)) * 0.5f,
                                v.scorePlate.y + 12.0f * k};
    }

    // Row C: Horizontal preview bar.
    const float prevCapW = 111.0f * v.captionScale;
    const float prevCapH = 84.0f * v.captionScale;
    v.previewCap = SDL_FPoint{contentX, std::round(yC + (rowCH - prevCapH) * 0.5f)};
    const float ppX = std::round(contentX + prevCapW + 14.0f * k);
    const float ppW = std::max(220.0f * k, contentX + contentW - ppX);
    v.previewPlate = SDL_FRect{ppX, yC + 4.0f * k, ppW, rowCH - 8.0f * k};

    const int nPrev = std::max(1, L.maxPreview);
    const float innerW = std::max(120.0f * k, ppW - 24.0f * k);
    const float pitchFit = innerW / float(nPrev);
    v.previewBallScale = std::clamp((pitchFit - 5.0f * k) / v.cell, 0.45f, 0.78f);
    const float ballSz = v.cell * v.previewBallScale;
    const float ballGap = (nPrev > 1)
                              ? std::clamp((innerW - float(nPrev) * ballSz) / float(nPrev - 1),
                                           2.0f * k, 12.0f * k)
                              : 0.0f;
    v.previewStep = ballSz + ballGap;
    const float totalBallsW = float(nPrev) * ballSz + float(std::max(0, nPrev - 1)) * ballGap;
    v.previewVertical = false;
    v.previewOrigin = SDL_FPoint{
        ppX + (ppW - totalBallsW) * 0.5f + ballSz * 0.5f,
        v.previewPlate.y + v.previewPlate.h * 0.5f
    };

    // Row D: Board & bezel.
    v.bezelDst = SDL_FRect{bezelX, yD, bezelW, bezelH};
    v.boardRect = SDL_FRect{bezelX + bezelLeft, yD + bezelTop, boardSide, boardSide};

    // Row E: Bottom thumb controls (Undo, Sound, Music, New).
    const float btnH = std::max(72.0f * k, minTouch);
    const float btnY = std::round(yE + (rowEH - btnH) * 0.5f);
    const float audioS = std::max(82.0f * k, minTouch);
    const float audioY = std::round(yE + (rowEH - audioS) * 0.5f);
    const float wideW = std::max(168.0f * k, minTouch * 1.6f);
    const float usedW = wideW * 2.0f + audioS * 2.0f;
    const float btnGap = std::max(12.0f * k, (contentW - usedW) / 3.0f);
    const float startX = std::round(contentX + (contentW - (usedW + btnGap * 3.0f)) * 0.5f);
    v.undoBtn = SDL_FRect{startX, btnY, wideW, btnH};
    v.soundBtn = SDL_FRect{v.undoBtn.x + wideW + btnGap, audioY, audioS, audioS};
    v.musicBtn = SDL_FRect{v.soundBtn.x + audioS + btnGap, audioY, audioS, audioS};
    v.newBtn = SDL_FRect{v.musicBtn.x + audioS + btnGap, btnY, wideW, btnH};

    return v;
}

} // namespace

GameView computeGameView(const AlsLayout& layout, bool timeBased, const ViewInputs& in) {
    if (!in.touchUi) {
        return makeBakedView(layout, timeBased, in);
    }
    if (in.screenH > in.screenW) {
        return makePortraitView(layout, timeBased, in);
    }
    return makeWideLandscapeView(layout, timeBased, in);
}
