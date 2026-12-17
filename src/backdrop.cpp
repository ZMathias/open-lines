#include "backdrop.h"
#include "procedural_assets.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

void drawCornerGradient(SDL_Renderer* renderer, int w, int h, const AlsLayout& L) {
    if (!renderer || w <= 0 || h <= 0) return;

    auto toFColor = [](SDL_Color c) {
        return SDL_FColor{float(c.r) / 255.0f, float(c.g) / 255.0f,
                          float(c.b) / 255.0f, float(c.a) / 255.0f};
    };
    const SDL_FColor cTL = toFColor(L.bgTL);
    const SDL_FColor cTR = toFColor(L.bgTR);
    const SDL_FColor cBL = toFColor(L.bgBL);
    const SDL_FColor cBR = toFColor(L.bgBR);
    auto bilerp = [&](float u, float v) {
        auto mixC = [](float a, float b, float c, float d, float uu, float vv) {
            const float top = a + (b - a) * uu;
            const float bot = c + (d - c) * uu;
            return top + (bot - top) * vv;
        };
        return SDL_FColor{
            mixC(cTL.r, cTR.r, cBL.r, cBR.r, u, v),
            mixC(cTL.g, cTR.g, cBL.g, cBR.g, u, v),
            mixC(cTL.b, cTR.b, cBL.b, cBR.b, u, v),
            1.0f
        };
    };

    constexpr int kCols = 8;
    constexpr int kRows = 16;
    const float fw = float(w);
    const float fh = float(h);
    SDL_Vertex verts[(kCols + 1) * (kRows + 1)]{};
    for (int r = 0; r <= kRows; ++r) {
        const float v = float(r) / float(kRows);
        for (int c = 0; c <= kCols; ++c) {
            const float u = float(c) / float(kCols);
            SDL_Vertex& vert = verts[r * (kCols + 1) + c];
            vert.position = SDL_FPoint{fw * u, fh * v};
            vert.color = bilerp(u, v);
        }
    }
    int indices[kCols * kRows * 6]{};
    int ii = 0;
    for (int r = 0; r < kRows; ++r) {
        for (int c = 0; c < kCols; ++c) {
            const int i0 = r * (kCols + 1) + c;
            const int i1 = i0 + 1;
            const int i2 = i0 + (kCols + 1);
            const int i3 = i2 + 1;
            indices[ii++] = i0;
            indices[ii++] = i1;
            indices[ii++] = i3;
            indices[ii++] = i0;
            indices[ii++] = i3;
            indices[ii++] = i2;
        }
    }
    SDL_RenderGeometry(renderer, nullptr, verts, (kCols + 1) * (kRows + 1), indices, ii);
}

void drawPlaceholderPlate(SDL_Renderer* renderer, const SDL_FRect& r) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 18, 30, 52, 225);
    SDL_RenderFillRect(renderer, &r);
    SDL_SetRenderDrawColor(renderer, 78, 124, 182, 210);
    SDL_RenderRect(renderer, &r);
}

} // namespace

namespace Backdrop {

void drawNineSlice(SDL_Renderer* renderer, SDL_Texture* tex,
                   const SDL_FRect& src, const SDL_FRect& dst,
                   float borderL, float borderT, float borderR, float borderB) {
    if (!renderer || !tex || dst.w <= 0.0f || dst.h <= 0.0f || src.w <= 0.0f || src.h <= 0.0f) {
        return;
    }

    const float bl = std::min(borderL, src.w * 0.45f);
    const float br = std::min(borderR, src.w * 0.45f);
    const float bt = std::min(borderT, src.h * 0.45f);
    const float bb = std::min(borderB, src.h * 0.45f);

    const float scaleX = (dst.w < bl + br) ? (dst.w / std::max(1.0f, bl + br)) : 1.0f;
    const float scaleY = (dst.h < bt + bb) ? (dst.h / std::max(1.0f, bt + bb)) : 1.0f;
    const float dl = bl * scaleX;
    const float dr = br * scaleX;
    const float dt = bt * scaleY;
    const float db = bb * scaleY;

    const float sx[4] = {src.x, src.x + bl, src.x + src.w - br, src.x + src.w};
    const float sy[4] = {src.y, src.y + bt, src.y + src.h - bb, src.y + src.h};
    const float dx[4] = {dst.x, dst.x + dl, dst.x + dst.w - dr, dst.x + dst.w};
    const float dy[4] = {dst.y, dst.y + dt, dst.y + dst.h - db, dst.y + dst.h};

    for (int row = 0; row < 3; ++row) {
        const float sh = sy[row + 1] - sy[row];
        const float dh = dy[row + 1] - dy[row];
        if (sh <= 0.0f || dh <= 0.0f) continue;
        for (int col = 0; col < 3; ++col) {
            const float sw = sx[col + 1] - sx[col];
            const float dw = dx[col + 1] - dx[col];
            if (sw <= 0.0f || dw <= 0.0f) continue;
            const SDL_FRect s{sx[col], sy[row], sw, sh};
            const SDL_FRect d{dx[col], dy[row], dw, dh};
            SDL_RenderTexture(renderer, tex, &s, &d);
        }
    }
}

void draw(SDL_Renderer* renderer, const Assets& assets, const GameView& view, bool timeBased) {
    if (!renderer) return;
    const AlsLayout& L = assets.layout();

    drawCornerGradient(renderer, view.canvasW, view.canvasH, L);

    if (assets.isProcedural() && assets.chromeCache()) {
        ProceduralAssets::ChromeCache* cc = assets.chromeCache();
        float rsx = 1.0f;
        float rsy = 1.0f;
        SDL_GetRenderScale(renderer, &rsx, &rsy);
        const float rs = std::clamp(std::max(rsx, rsy), 1.0f, 4.0f);
        const float cellRatio = view.cell / 80.0f;

        auto drawProcPanel = [&](ProceduralAssets::PanelKind kind, const SDL_FRect& dst, float baseRadius) {
            if (dst.w <= 0.0f || dst.h <= 0.0f) return;
            const int pw = std::max(8, int(std::lround(dst.w * rs)));
            const int ph = std::max(8, int(std::lround(dst.h * rs)));
            const float rad = std::clamp(baseRadius * rs, 2.0f, std::min(float(pw), float(ph)) * 0.45f);
            if (SDL_Texture* tex = cc->panelTexture(renderer, kind, pw, ph, rad)) {
                SDL_RenderTexture(renderer, tex, nullptr, &dst);
            }
        };

        drawProcPanel(ProceduralAssets::PanelKind::Bezel, view.bezelDst, 6.0f * cellRatio);
        drawProcPanel(ProceduralAssets::PanelKind::ScorePlate, view.scorePlate, 13.0f * cellRatio);
        if (timeBased) {
            drawProcPanel(ProceduralAssets::PanelKind::ScorePlate, view.timePlate, 13.0f * cellRatio);
        }
        drawProcPanel(ProceduralAssets::PanelKind::PreviewWell, view.previewPlate, 13.0f * cellRatio);
        return;
    }

    SDL_Texture* sheet = assets.sheet();
    if (!assets.hasOriginalArt() || !sheet) {
        if (view.bezelDst.w > 0.0f && view.bezelDst.h > 0.0f) {
            drawPlaceholderPlate(renderer, view.bezelDst);
        }
        drawPlaceholderPlate(renderer, view.scorePlate);
        if (timeBased) drawPlaceholderPlate(renderer, view.timePlate);
        drawPlaceholderPlate(renderer, view.previewPlate);
        return;
    }

    SDL_ScaleMode prevMode = SDL_SCALEMODE_NEAREST;
    SDL_GetTextureScaleMode(sheet, &prevMode);
    SDL_SetTextureScaleMode(sheet, SDL_SCALEMODE_LINEAR);

    const float sx = L.sheetScaleX > 0.0f ? L.sheetScaleX : 1.0f;
    const float sy = L.sheetScaleY > 0.0f ? L.sheetScaleY : 1.0f;

    // 1. Board bezel crop from set3 sheet: (323, 105, 740, 740).
    if (view.bezelDst.w > 0.0f && view.bezelDst.h > 0.0f) {
        const SDL_FRect bezelSrc{323.0f * sx, 105.0f * sy, 740.0f * sx, 740.0f * sy};
        SDL_RenderTexture(renderer, sheet, &bezelSrc, &view.bezelDst);
    }

    // 2. Score & Time plates: clean left plate crop (26, 266, 264, 83).
    const SDL_FRect plateSrc{26.0f * sx, 266.0f * sy, 264.0f * sx, 83.0f * sy};
    const float pbX = 12.0f * sx;
    const float pbY = 12.0f * sy;
    if (view.scorePlate.w > 0.0f && view.scorePlate.h > 0.0f) {
        drawNineSlice(renderer, sheet, plateSrc, view.scorePlate, pbX, pbY, pbX, pbY);
    }
    if (timeBased && view.timePlate.w > 0.0f && view.timePlate.h > 0.0f) {
        drawNineSlice(renderer, sheet, plateSrc, view.timePlate, pbX, pbY, pbX, pbY);
    }

    // 3. Preview plate: clean recessed well crop (1099, 132, 132, 708).
    if (view.previewPlate.w > 0.0f && view.previewPlate.h > 0.0f) {
        const SDL_FRect prevSrc{1099.0f * sx, 132.0f * sy, 132.0f * sx, 708.0f * sy};
        const float rbX = 14.0f * sx;
        const float rbY = 14.0f * sy;
        drawNineSlice(renderer, sheet, prevSrc, view.previewPlate, rbX, rbY, rbX, rbY);
    }

    SDL_SetTextureScaleMode(sheet, prevMode);
}

} // namespace Backdrop
