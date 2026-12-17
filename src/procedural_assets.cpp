#include "procedural_assets.h"
#include "procedural_glyphs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr float kPi = 3.14159265358979323846f;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct RGBA {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 0.0f;
};

inline float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }

inline float smoothstep(float e0, float e1, float x) {
    const float t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}

inline Vec3 add3(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 sub3(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 mul3(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot3(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len3(Vec3 a) { return std::sqrt(dot3(a, a)); }
inline Vec3 norm3(Vec3 a) {
    const float l = len3(a);
    return l > 1e-6f ? mul3(a, 1.0f / l) : Vec3{0.0f, 0.0f, 1.0f};
}

inline RGBA overBlend(RGBA dst, RGBA src) {
    const float sa = clamp01(src.a);
    const float da = clamp01(dst.a);
    const float outA = sa + da * (1.0f - sa);
    if (outA < 1e-6f) return {0.0f, 0.0f, 0.0f, 0.0f};
    return {
        (src.r * sa + dst.r * da * (1.0f - sa)) / outA,
        (src.g * sa + dst.g * da * (1.0f - sa)) / outA,
        (src.b * sa + dst.b * da * (1.0f - sa)) / outA,
        outA
    };
}

inline void writePixel(std::vector<uint8_t>& px, int w, int h, int x, int y, RGBA c) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    uint8_t* p = px.data() + (size_t(y) * size_t(w) + size_t(x)) * 4;
    p[0] = uint8_t(std::lround(clamp01(c.r) * 255.0f));
    p[1] = uint8_t(std::lround(clamp01(c.g) * 255.0f));
    p[2] = uint8_t(std::lround(clamp01(c.b) * 255.0f));
    p[3] = uint8_t(std::lround(clamp01(c.a) * 255.0f));
}

inline SDL_Texture* createTex(SDL_Renderer* r, const uint8_t* px, int w, int h,
                              SDL_ScaleMode scaleMode = SDL_SCALEMODE_LINEAR,
                              SDL_BlendMode blendMode = SDL_BLENDMODE_BLEND) {
    if (!r || !px || w <= 0 || h <= 0) return nullptr;
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t) return nullptr;
    SDL_UpdateTexture(t, nullptr, px, w * 4);
    SDL_SetTextureBlendMode(t, blendMode);
    SDL_SetTextureScaleMode(t, scaleMode);
    return t;
}

inline float sdRoundBox(float px, float py, float hw, float hh, float r) {
    const float qx = std::abs(px) - hw + r;
    const float qy = std::abs(py) - hh + r;
    const float ox = std::max(qx, 0.0f);
    const float oy = std::max(qy, 0.0f);
    return std::hypot(ox, oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

inline float sdSegmentSq(float px, float py, float x0, float y0, float x1, float y1) {
    const float vx = x1 - x0;
    const float vy = y1 - y0;
    const float wx = px - x0;
    const float wy = py - y0;
    const float c2 = vx * vx + vy * vy;
    const float t = (c2 > 1e-8f) ? clamp01((wx * vx + wy * vy) / c2) : 0.0f;
    const float dx = wx - t * vx;
    const float dy = wy - t * vy;
    return dx * dx + dy * dy;
}

// Signed distance to a vector shape (positive inside, negative outside).
float shapeSignedDist(ProceduralGlyphs::ShapeId id, float px, float py, float maxSearch) {
    using namespace ProceduralGlyphs;
    const VecShape& sh = kShapes[int(id)];
    const int16_t pfx = int16_t(std::clamp(std::lround(px * 16.0f), -32000L, 32000L));
    const int16_t pfy = int16_t(std::clamp(std::lround(py * 16.0f), -32000L, 32000L));
    const int32_t mfx = int32_t(std::ceil(maxSearch * 16.0f));

    float minD2 = maxSearch * maxSearch;
    bool inside = false;

    for (uint16_t li = 0; li < sh.loopCount; ++li) {
        const VecLoop& lp = kLoops[sh.loopOffset + li];
        const bool inBBox = (pfx >= lp.minX && pfx <= lp.maxX && pfy >= lp.minY && pfy <= lp.maxY);
        const bool nearBBox = (int32_t(pfx) >= int32_t(lp.minX) - mfx &&
                               int32_t(pfx) <= int32_t(lp.maxX) + mfx &&
                               int32_t(pfy) >= int32_t(lp.minY) - mfx &&
                               int32_t(pfy) <= int32_t(lp.maxY) + mfx);
        if (!inBBox && !nearBBox) continue;

        const uint16_t n = lp.ptCount;
        const VecPt16* pts = kPoints + lp.ptOffset;
        for (uint16_t i = 0; i < n; ++i) {
            const VecPt16& a = pts[i];
            const VecPt16& b = pts[(i + 1 < n) ? (i + 1) : 0];
            const float ax = float(a.x) * (1.0f / 16.0f);
            const float ay = float(a.y) * (1.0f / 16.0f);
            const float bx = float(b.x) * (1.0f / 16.0f);
            const float by = float(b.y) * (1.0f / 16.0f);

            if (inBBox && ((ay > py) != (by > py))) {
                const float xCross = (bx - ax) * (py - ay) / (by - ay) + ax;
                if (px < xCross) inside = !inside;
            }
            if (nearBBox) {
                const float d2 = sdSegmentSq(px, py, ax, ay, bx, by);
                if (d2 < minD2) minD2 = d2;
            }
        }
    }

    const float dist = std::sqrt(minD2);
    return inside ? dist : -dist;
}

// Evaluate SDF over an image region for bevel/normal shading + crisp anti-aliasing.
void computeShapeSdfGrid(ProceduralGlyphs::ShapeId id, int dstW, int dstH,
                         float offX, float offY, float scale, float maxSearch,
                         std::vector<float>& outSdf) {
    outSdf.assign(size_t(dstW) * size_t(dstH), -maxSearch);
    const float invScale = 1.0f / std::max(0.01f, scale);
    const float searchNative = maxSearch * invScale;
    for (int y = 0; y < dstH; ++y) {
        const float py = (float(y) + 0.5f - offY) * invScale;
        for (int x = 0; x < dstW; ++x) {
            const float px = (float(x) + 0.5f - offX) * invScale;
            outSdf[size_t(y) * size_t(dstW) + size_t(x)] =
                shapeSignedDist(id, px, py, searchNative) * scale;
        }
    }
}

void computeTwoPartSdfGrid(ProceduralGlyphs::ShapeId idA, float offAx, float offAy,
                           ProceduralGlyphs::ShapeId idB, float offBx, float offBy,
                           int dstW, int dstH, float scale, float maxSearch,
                           std::vector<float>& outSdf) {
    outSdf.assign(size_t(dstW) * size_t(dstH), -maxSearch);
    const float invScale = 1.0f / std::max(0.01f, scale);
    const float searchNative = maxSearch * invScale;
    for (int y = 0; y < dstH; ++y) {
        for (int x = 0; x < dstW; ++x) {
            const float sx = float(x) + 0.5f;
            const float sy = float(y) + 0.5f;
            const float dA = shapeSignedDist(idA, (sx - offAx) * invScale, (sy - offAy) * invScale, searchNative);
            const float dB = shapeSignedDist(idB, (sx - offBx) * invScale, (sy - offBy) * invScale, searchNative);
            outSdf[size_t(y) * size_t(dstW) + size_t(x)] = std::max(dA, dB) * scale;
        }
    }
}

// Color palette matching Blue Star Set 3:
// 0 black, 1 blue, 2 red, 3 white, 4 yellow, 5 green, 6 orange, 7 lblue, 8 purple
inline Vec3 regularColorAlbedo(int idx) {
    static constexpr Vec3 kColors[9] = {
        {0.18f, 0.19f, 0.22f}, // 0 black
        {0.07f, 0.42f, 0.98f}, // 1 blue
        {0.96f, 0.05f, 0.05f}, // 2 red
        {0.96f, 0.93f, 0.89f}, // 3 white
        {0.98f, 0.89f, 0.06f}, // 4 yellow
        {0.28f, 0.88f, 0.07f}, // 5 green
        {0.99f, 0.54f, 0.05f}, // 6 orange
        {0.06f, 0.78f, 0.96f}, // 7 lblue
        {0.94f, 0.12f, 0.92f}, // 8 purple
    };
    return kColors[std::clamp(idx, 0, 8)];
}

inline Vec3 rainbowSpectrum(float t) {
    t = t - std::floor(t);
    const float h = t * 6.0f;
    const int seg = int(std::floor(h)) % 6;
    const float f = h - std::floor(h);
    switch (seg) {
    case 0: return {0.08f, 0.88f, mixf(0.20f, 0.95f, f)}; // green -> cyan
    case 1: return {0.06f, mixf(0.88f, 0.25f, f), 0.98f}; // cyan -> blue
    case 2: return {mixf(0.10f, 0.95f, f), 0.10f, 0.94f}; // blue -> magenta
    case 3: return {0.98f, 0.08f, mixf(0.90f, 0.10f, f)}; // magenta -> red
    case 4: return {0.98f, mixf(0.12f, 0.94f, f), 0.06f}; // red -> yellow
    default: return {mixf(0.96f, 0.12f, f), 0.92f, 0.08f}; // yellow -> green
    }
}

Vec3 shadeSphereNormal(Vec3 n, Vec3 albedo, bool metallic = false) {
    const Vec3 lKey = norm3({-0.43f, -0.45f, 0.78f});
    const Vec3 lBounce = norm3({0.58f, 0.58f, 0.28f});
    const Vec3 hKey = norm3(add3(lKey, Vec3{0.0f, 0.0f, 1.0f}));

    const float ndotl1 = std::max(0.0f, dot3(n, lKey));
    const float ndotl2 = std::max(0.0f, dot3(n, lBounce));
    const float ndoth = std::max(0.0f, dot3(n, hKey));

    const float ambient = metallic ? 0.18f : 0.20f;
    const float diff = 0.78f * ndotl1 + 0.22f * ndotl2;
    const float shininess = metallic ? 40.0f : 26.0f;
    const float specStrength = metallic ? 0.72f : 0.42f;
    const float spec = specStrength * std::pow(ndoth, shininess);
    const float fresnel = 0.06f * std::pow(1.0f - std::max(0.0f, n.z), 3.0f);

    const Vec3 specTint{
        mixf(albedo.x, 1.0f, 0.72f),
        mixf(albedo.y, 1.0f, 0.72f),
        mixf(albedo.z, 1.0f, 0.72f)
    };
    const float illum = ambient + diff;
    return {
        clamp01(albedo.x * illum + specTint.x * spec + fresnel),
        clamp01(albedo.y * illum + specTint.y * spec + fresnel),
        clamp01(albedo.z * illum + specTint.z * spec + fresnel)
    };
}

// Render a 3D ball tile (Regular, TwoColor, or Joker) into an atlas region.
enum class BallStyle { Regular, TwoColor, Joker };

void renderBallTile(std::vector<uint8_t>& atlas, int atlasW, int ox, int oy, int cell,
                    BallStyle style, int c1, int c2) {
    const float fCell = float(cell);
    const float cx = 0.49375f * fCell;
    const float cy = 0.48125f * fCell;
    const float rad = 0.375f * fCell;
    const float shCx = cx + 0.072f * fCell;
    const float shCy = cy + 0.072f * fCell;
    const float shRad = 0.365f * fCell;
    const float shFeather = std::max(1.2f, 0.105f * fCell);

    const Vec3 a1 = regularColorAlbedo(c1);
    const Vec3 a2 = regularColorAlbedo(c2);
    constexpr int kSS = 3;
    const float invSS = 1.0f / float(kSS);

    for (int y = 0; y < cell; ++y) {
        for (int x = 0; x < cell; ++x) {
            RGBA accum{};
            for (int sy = 0; sy < kSS; ++sy) {
                for (int sx = 0; sx < kSS; ++sx) {
                    const float px = float(x) + (float(sx) + 0.5f) * invSS;
                    const float py = float(y) + (float(sy) + 0.5f) * invSS;

                    // Soft drop shadow underneath
                    const float sd = std::hypot(px - shCx, py - shCy);
                    const float shA = 0.56f * (1.0f - smoothstep(shRad - shFeather * 0.45f,
                                                                 shRad + shFeather * 0.75f, sd));
                    RGBA sample{0.0f, 0.0f, 0.0f, shA};

                    const float dx = (px - cx) / rad;
                    const float dy = (py - cy) / rad;
                    const float r2 = dx * dx + dy * dy;
                    if (r2 < 1.0f) {
                        const float nz = std::sqrt(std::max(0.0f, 1.0f - r2));
                        const Vec3 n{dx, dy, nz};
                        Vec3 albedo = a1;
                        if (style == BallStyle::TwoColor) {
                            const bool q = ((px < cx && py < cy) || (px >= cx && py >= cy));
                            albedo = q ? a1 : a2;
                        } else if (style == BallStyle::Joker) {
                            const float band = (dx * 0.72f + dy * 0.70f) * 1.08f +
                                               0.15f * std::sin(dy * 4.2f - dx * 2.4f) + 0.52f;
                            albedo = rainbowSpectrum(band);
                        }
                        const Vec3 lit = shadeSphereNormal(n, albedo, false);
                        const float edgeDist = (1.0f - std::sqrt(r2)) * rad;
                        const float sphereA = smoothstep(-0.55f, 0.65f, edgeDist);
                        sample = overBlend(sample, RGBA{lit.x, lit.y, lit.z, sphereA});
                    }
                    accum.r += sample.r;
                    accum.g += sample.g;
                    accum.b += sample.b;
                    accum.a += sample.a;
                }
            }
            const float invN = 1.0f / float(kSS * kSS);
            accum.r *= invN;
            accum.g *= invN;
            accum.b *= invN;
            accum.a *= invN;
            writePixel(atlas, atlasW, atlasW * 7 / 6, ox + x, oy + y, accum);
        }
    }
}

void renderEmptyTile(std::vector<uint8_t>& atlas, int atlasW, int atlasH,
                     int ox, int oy, int cell, bool highlight) {
    const float fCell = float(cell);
    const float bevelW = std::max(2.0f, 0.044f * fCell);
    for (int y = 0; y < cell; ++y) {
        const float v = (float(y) + 0.5f) / fCell;
        for (int x = 0; x < cell; ++x) {
            const float u = (float(x) + 0.5f) / fCell;
            // Smooth off-center specular dome around (0.18, 0.18) clamped like Set 3 empty.jpg
            const float dGlow = std::hypot(u - 0.17f, v - 0.17f);
            float base = 1.02f - 0.31f * dGlow;
            base = clamp01(base);
            float r = base;
            float g = base;
            float b = clamp01(base + 0.012f);

            if (highlight) {
                r = clamp01(mixf(0.76f, 0.96f, base));
                g = clamp01(mixf(0.84f, 0.98f, base));
                b = clamp01(mixf(0.95f, 1.00f, base));
            }

            // Outer 3.5px 3D bevel frame
            const float dLeft = float(x) + 0.5f;
            const float dTop = float(y) + 0.5f;
            const float dRight = fCell - dLeft;
            const float dBot = fCell - dTop;
            const float dMin = std::min(std::min(dLeft, dRight), std::min(dTop, dBot));
            if (dMin < bevelW) {
                const float t = dMin / bevelW;
                const bool isTopLeft = (dLeft < dRight && dLeft < dBot) || (dTop < dBot && dTop < dRight);
                if (isTopLeft) {
                    const float edgeCol = highlight ? mixf(0.72f, 0.93f, t) : mixf(0.68f, 0.93f, t);
                    r = highlight ? edgeCol * 0.94f : edgeCol;
                    g = highlight ? edgeCol * 0.97f : edgeCol;
                    b = highlight ? mixf(0.88f, 0.98f, t) : mixf(0.70f, 0.95f, t);
                } else {
                    const float edgeCol = mixf(0.47f, 0.78f, t);
                    r = highlight ? mixf(0.52f, 0.78f, t) : edgeCol;
                    g = highlight ? mixf(0.65f, 0.84f, t) : edgeCol;
                    b = highlight ? mixf(0.76f, 0.92f, t) : mixf(0.49f, 0.79f, t);
                }
            }
            writePixel(atlas, atlasW, atlasH, ox + x, oy + y, RGBA{r, g, b, 1.0f});
        }
    }
}

void renderVectorBadgePiece(std::vector<uint8_t>& atlas, int atlasW, int atlasH,
                            int ox, int oy, int cell, ProceduralGlyphs::ShapeId shapeId,
                            bool rainbow) {
    const float scale = float(cell) / 80.0f;
    const float shadowOff = 3.6f * scale;
    const float shadowBlur = std::max(1.2f, 2.8f * scale);
    const float bevelW = std::max(1.2f, 2.2f * scale);

    std::vector<float> sdf;
    std::vector<float> shSdf;
    computeShapeSdfGrid(shapeId, cell, cell, 0.0f, 0.0f, scale, bevelW + 2.0f, sdf);
    computeShapeSdfGrid(shapeId, cell, cell, shadowOff, shadowOff, scale, shadowBlur + 2.0f, shSdf);

    for (int y = 0; y < cell; ++y) {
        const float fy = float(y) / float(cell);
        for (int x = 0; x < cell; ++x) {
            const float fx = float(x) / float(cell);
            const size_t idx = size_t(y) * size_t(cell) + size_t(x);
            const float d = sdf[idx];
            const float dSh = shSdf[idx];

            const float shA = 0.50f * smoothstep(-shadowBlur, shadowBlur * 0.45f, dSh);
            RGBA out{0.0f, 0.0f, 0.0f, shA};

            const float bodyA = smoothstep(-0.65f, 0.65f, d);
            if (bodyA > 0.001f) {
                // Height-map gradient for 2.5D bevel normal
                const float dL = sdf[size_t(y) * size_t(cell) + size_t(std::max(0, x - 1))];
                const float dR = sdf[size_t(y) * size_t(cell) + size_t(std::min(cell - 1, x + 1))];
                const float dU = sdf[size_t(std::max(0, y - 1)) * size_t(cell) + size_t(x)];
                const float dD = sdf[size_t(std::min(cell - 1, y + 1)) * size_t(cell) + size_t(x)];

                auto hProfile = [&](float dist) { return smoothstep(0.0f, bevelW * 1.4f, dist); };
                const float gx = (hProfile(dR) - hProfile(dL)) * 1.35f;
                const float gy = (hProfile(dD) - hProfile(dU)) * 1.35f;
                const Vec3 n = norm3({-gx, -gy, 1.0f});
                const Vec3 l = norm3({-0.55f, -0.55f, 0.63f});
                const Vec3 h = norm3(add3(l, Vec3{0.0f, 0.0f, 1.0f}));
                const float diff = 0.30f + 0.72f * std::max(0.0f, dot3(n, l));
                const float spec = 0.38f * std::pow(std::max(0.0f, dot3(n, h)), 18.0f);

                Vec3 albedo;
                if (rainbow) {
                    const float band = fx * 0.92f + fy * 0.58f + 0.15f;
                    albedo = rainbowSpectrum(band);
                } else {
                    // Magnet: dark graphite U-arch transitioning to bright red poles
                    const float tipBlend = smoothstep(0.60f, 0.645f, fy);
                    albedo = {
                        mixf(0.14f, 0.94f, tipBlend),
                        mixf(0.15f, 0.09f, tipBlend),
                        mixf(0.18f, 0.09f, tipBlend)
                    };
                }
                const RGBA fg{
                    clamp01(albedo.x * diff + spec),
                    clamp01(albedo.y * diff + spec),
                    clamp01(albedo.z * diff + spec),
                    bodyA
                };
                out = overBlend(out, fg);
            }
            writePixel(atlas, atlasW, atlasH, ox + x, oy + y, out);
        }
    }
}

// ---------- 3D SDF Helpers for Dynamite, Propeller, Paint Bucket, Hourglass ----------

inline float sdCapsule3(Vec3 p, Vec3 a, Vec3 b, float r) {
    const Vec3 pa = sub3(p, a);
    const Vec3 ba = sub3(b, a);
    const float h = clamp01(dot3(pa, ba) / std::max(1e-6f, dot3(ba, ba)));
    return len3(sub3(pa, mul3(ba, h))) - r;
}

inline float sdCappedCylinderY(Vec3 p, float h, float r) {
    const float dx = std::hypot(p.x, p.z) - r;
    const float dy = std::abs(p.y) - h;
    return std::min(std::max(dx, dy), 0.0f) + std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f));
}

inline float sdConeFrustumY(Vec3 p, float r1, float r2, float h) {
    const float qx = std::hypot(p.x, p.z);
    const float qy = p.y;
    const float k1x = r2, k1y = h;
    const float k2x = r2 - r1, k2y = 2.0f * h;
    const float cax = qx - std::min(qx, (qy < 0.0f) ? r1 : r2);
    const float cay = std::abs(qy) - h;
    const float k2dot = k2x * k2x + k2y * k2y;
    const float t = clamp01(((k1x - qx) * k2x + (k1y - qy) * k2y) / std::max(1e-6f, k2dot));
    const float cbx = qx - k1x + k2x * t;
    const float cby = qy - k1y + k2y * t;
    const float s = (cbx < 0.0f && cay < 0.0f) ? -1.0f : 1.0f;
    return s * std::sqrt(std::min(cax * cax + cay * cay, cbx * cbx + cby * cby));
}

inline float sdBox3(Vec3 p, Vec3 b) {
    const float qx = std::abs(p.x) - b.x;
    const float qy = std::abs(p.y) - b.y;
    const float qz = std::abs(p.z) - b.z;
    return len3({std::max(qx, 0.0f), std::max(qy, 0.0f), std::max(qz, 0.0f)}) +
           std::min(std::max(qx, std::max(qy, qz)), 0.0f);
}

inline float sdTorusY(Vec3 p, float R, float r) {
    const float qx = std::hypot(p.x, p.z) - R;
    return std::hypot(qx, p.y) - r;
}

inline Vec3 rotX(Vec3 p, float a) {
    const float c = std::cos(a), s = std::sin(a);
    return {p.x, c * p.y - s * p.z, s * p.y + c * p.z};
}
inline Vec3 rotY(Vec3 p, float a) {
    const float c = std::cos(a), s = std::sin(a);
    return {c * p.x + s * p.z, p.y, -s * p.x + c * p.z};
}
inline Vec3 rotZ(Vec3 p, float a) {
    const float c = std::cos(a), s = std::sin(a);
    return {c * p.x - s * p.y, s * p.x + c * p.y, p.z};
}

void renderDynamite(std::vector<uint8_t>& atlas, int atlasW, int atlasH,
                    int ox, int oy, int cell) {
    // 2D-projected 3D tilted stick + curved braided fuse with soft drop shadow
    const float fCell = float(cell);
    const Vec2 A{0.34f * fCell, 0.85f * fCell};
    const Vec2 B{0.58f * fCell, 0.25f * fCell};
    const float rStick = 0.072f * fCell;
    const float shOff = 0.055f * fCell;
    const float shFeather = std::max(1.2f, 0.065f * fCell);

    // Quadratic Bezier fuse emerging from B up and curving down-right
    const Vec2 F0{0.58f * fCell, 0.25f * fCell};
    const Vec2 F1{0.68f * fCell, 0.03f * fCell};
    const Vec2 F2{0.73f * fCell, 0.36f * fCell};
    auto fuseDist = [&](float px, float py, float& outT) {
        float best = 1e9f;
        outT = 0.0f;
        constexpr int kSteps = 16;
        Vec2 prev = F0;
        for (int i = 1; i <= kSteps; ++i) {
            const float t = float(i) / float(kSteps);
            const float u = 1.0f - t;
            const Vec2 cur{
                u * u * F0.x + 2.0f * u * t * F1.x + t * t * F2.x,
                u * u * F0.y + 2.0f * u * t * F1.y + t * t * F2.y
            };
            const float d2 = sdSegmentSq(px, py, prev.x, prev.y, cur.x, cur.y);
            if (d2 < best) {
                best = d2;
                outT = t;
            }
            prev = cur;
        }
        return std::sqrt(best);
    };

    const Vec2 axis{B.x - A.x, B.y - A.y};
    const float axisLen = std::hypot(axis.x, axis.y);
    const Vec2 dir{axis.x / axisLen, axis.y / axisLen};
    const Vec2 perp{-dir.y, dir.x};
    const float rFuse = std::max(0.9f, 0.014f * fCell);

    constexpr int kSS = 2;
    for (int y = 0; y < cell; ++y) {
        for (int x = 0; x < cell; ++x) {
            RGBA accum{};
            for (int sy = 0; sy < kSS; ++sy) {
                for (int sx = 0; sx < kSS; ++sx) {
                    const float px = float(x) + (float(sx) + 0.5f) * 0.5f;
                    const float py = float(y) + (float(sy) + 0.5f) * 0.5f;

                    // Drop shadow
                    float dummyT = 0.0f;
                    const float dStickSh = std::sqrt(sdSegmentSq(px - shOff, py - shOff, A.x, A.y, B.x, B.y)) - rStick;
                    const float dFuseSh = fuseDist(px - shOff, py - shOff, dummyT) - rFuse;
                    const float dSh = std::min(dStickSh, dFuseSh);
                    const float shA = 0.48f * (1.0f - smoothstep(-shFeather * 0.35f, shFeather, dSh));
                    RGBA c{0.0f, 0.0f, 0.0f, shA};

                    // Fuse
                    float ft = 0.0f;
                    const float dFuse = fuseDist(px, py, ft) - rFuse;
                    const float fuseA = smoothstep(0.75f, -0.55f, dFuse);
                    if (fuseA > 0.001f) {
                        const float sheen = 0.14f + 0.18f * (1.0f - ft);
                        c = overBlend(c, RGBA{sheen, sheen * 0.95f, sheen * 0.90f, fuseA});
                    }

                    // Cylindrical stick
                    const float relX = px - A.x;
                    const float relY = py - A.y;
                    const float along = relX * dir.x + relY * dir.y;
                    const float across = relX * perp.x + relY * perp.y;
                    const float uAlong = along / axisLen;
                    const float capCurve = std::sqrt(std::max(0.0f, 1.0f - std::pow(across / rStick, 2.0f))) * 0.025f;
                    const float dAlong = std::max(-along - capCurve * axisLen, along - axisLen - capCurve * axisLen);
                    const float dAcross = std::abs(across) - rStick;
                    const float dCyl = std::max(dAcross, dAlong);
                    const float stickA = smoothstep(0.65f, -0.65f, dCyl);
                    if (stickA > 0.001f) {
                        const float nx = std::clamp(across / rStick, -0.98f, 0.98f);
                        const float nz = std::sqrt(std::max(0.0f, 1.0f - nx * nx));
                        const Vec3 n = norm3({nx * perp.x, nx * perp.y, nz});
                        const Vec3 l = norm3({-0.55f, -0.45f, 0.70f});
                        const Vec3 h = norm3(add3(l, Vec3{0.0f, 0.0f, 1.0f}));
                        const float diff = 0.25f + 0.75f * std::max(0.0f, dot3(n, l));
                        const float spec = 0.35f * std::pow(std::max(0.0f, dot3(n, h)), 20.0f);
                        // Darken top end-cap seam slightly
                        const float capRim = (uAlong > 0.93f) ? 0.65f : 1.0f;
                        const RGBA stickC{
                            clamp01((0.94f * diff + spec) * capRim),
                            clamp01((0.08f * diff + spec * 0.65f) * capRim),
                            clamp01((0.07f * diff + spec * 0.65f) * capRim),
                            stickA
                        };
                        c = overBlend(c, stickC);
                    }
                    accum.r += c.r;
                    accum.g += c.g;
                    accum.b += c.b;
                    accum.a += c.a;
                }
            }
            accum.r *= 0.25f;
            accum.g *= 0.25f;
            accum.b *= 0.25f;
            accum.a *= 0.25f;
            writePixel(atlas, atlasW, atlasH, ox + x, oy + y, accum);
        }
    }
}

void renderPropellerFrame(std::vector<uint8_t>& atlas, int atlasW, int atlasH,
                          int ox, int oy, int cell, int frame) {
    // 5 frames spanning 120 deg (3-blade symmetry) -> 24 deg per frame
    const float baseAngle = float(frame) * (2.0f * kPi / 15.0f) - 0.15f;
    const float fCell = float(cell);
    const float shOff = 0.045f * fCell;

    auto sceneSdf = [&](Vec3 p, int& outMat) {
        // Hub sphere at origin
        const float dHub = len3(p) - 0.115f;
        float dBest = dHub;
        outMat = 1;

        for (int b = 0; b < 3; ++b) {
            const float ang = baseAngle + float(b) * (2.0f * kPi / 3.0f);
            Vec3 q = rotZ(p, -ang);
            // Blade extends from y=0.08 to y=0.80, widens toward r=0.58, twisted around Y
            if (q.y > 0.04f && q.y < 0.88f) {
                const float t = clamp01((q.y - 0.08f) / 0.72f);
                const float twist = 0.42f;
                const float ct = std::cos(twist), st = std::sin(twist);
                const float rx = ct * q.x - st * q.z;
                const float rz = st * q.x + ct * q.z;
                const float bladeHalfW = 0.065f + 0.165f * std::sin(std::pow(t, 0.72f) * kPi);
                const float bladeHalfL = 0.36f;
                const float dx = rx / std::max(0.03f, bladeHalfW);
                const float dy = (q.y - 0.44f) / bladeHalfL;
                const float planDist = (std::hypot(dx, dy) - 1.0f) * std::min(bladeHalfW, bladeHalfL);
                const float dBlade = std::max(planDist, std::abs(rz) - 0.018f) - 0.008f;
                if (dBlade < dBest) {
                    dBest = dBlade;
                    outMat = 2;
                }
            }
        }
        return dBest;
    };

    auto calcNorm = [&](Vec3 p) {
        constexpr float e = 0.003f;
        int m = 0;
        const float gx = sceneSdf({p.x + e, p.y, p.z}, m) - sceneSdf({p.x - e, p.y, p.z}, m);
        const float gy = sceneSdf({p.x, p.y + e, p.z}, m) - sceneSdf({p.x, p.y - e, p.z}, m);
        const float gz = sceneSdf({p.x, p.y, p.z + e}, m) - sceneSdf({p.x, p.y, p.z - e}, m);
        return norm3({gx, gy, gz});
    };

    constexpr int kSS = 2;
    for (int y = 0; y < cell; ++y) {
        for (int x = 0; x < cell; ++x) {
            RGBA accum{};
            for (int sy = 0; sy < kSS; ++sy) {
                for (int sx = 0; sx < kSS; ++sx) {
                    const float px = float(x) + (float(sx) + 0.5f) * 0.5f;
                    const float py = float(y) + (float(sy) + 0.5f) * 0.5f;
                    const float u = (px / fCell - 0.49f) * 1.92f;
                    const float v = (py / fCell - 0.49f) * 1.92f;

                    // Shadow sample offset
                    const float us = ((px - shOff) / fCell - 0.49f) * 1.92f;
                    const float vs = ((py - shOff) / fCell - 0.49f) * 1.92f;
                    int sm = 0;
                    const float dSh = sceneSdf({us, vs, 0.0f}, sm);
                    const float shA = 0.42f * (1.0f - smoothstep(-0.02f, 0.11f, dSh));
                    RGBA col{0.0f, 0.0f, 0.0f, shA};

                    // Orthographic raymarch from z = +0.55 toward -0.55
                    float t = 0.0f;
                    bool hit = false;
                    int mat = 0;
                    float minDist = 1.0f;
                    for (int step = 0; step < 26; ++step) {
                        const Vec3 p{u, v, 0.55f - t};
                        const float d = sceneSdf(p, mat);
                        minDist = std::min(minDist, d);
                        if (d < 0.0025f) {
                            hit = true;
                            break;
                        }
                        t += d;
                        if (t > 1.15f) break;
                    }
                    if (hit) {
                        const Vec3 p{u, v, 0.55f - t};
                        const Vec3 n = calcNorm(p);
                        // Studio chrome reflection + upper-left key light (matches Set 3 bright TL blades)
                        const Vec3 l = norm3({-0.55f, -0.55f, 0.63f});
                        const Vec3 h = norm3(add3(l, Vec3{0.0f, 0.0f, 1.0f}));
                        const float ndotl = std::max(0.0f, dot3(n, l));
                        const float spec = std::pow(std::max(0.0f, dot3(n, h)), 28.0f);
                        // Smooth sky/ground metallic gradient driven by surface normal orientation
                        const float bladeEnv = clamp01(0.56f - 0.45f * n.x - 0.45f * n.y + 0.25f * n.z);
                        float lum = (mat == 1)
                            ? clamp01(0.28f + 0.55f * ndotl + 0.78f * spec)
                            : clamp01(0.24f + 0.54f * bladeEnv + 0.35f * ndotl + 0.42f * spec);
                        if (mat == 2) {
                            // Subtle directional shading across blade angle (upper-left blades glow white-silver)
                            const float posBoost = clamp01(0.55f - 0.45f * p.x - 0.45f * p.y);
                            lum = clamp01(mixf(0.32f, 0.98f, posBoost) * (0.65f + 0.35f * ndotl) + 0.28f * spec);
                        }
                        col = overBlend(col, RGBA{lum, lum * 1.01f, clamp01(lum * 1.03f), 1.0f});
                    }
                    accum.r += col.r;
                    accum.g += col.g;
                    accum.b += col.b;
                    accum.a += col.a;
                }
            }
            accum.r *= 0.25f;
            accum.g *= 0.25f;
            accum.b *= 0.25f;
            accum.a *= 0.25f;
            writePixel(atlas, atlasW, atlasH, ox + x, oy + y, accum);
        }
    }
}

void renderPaintBucket(std::vector<uint8_t>& atlas, int atlasW, int atlasH,
                       int ox, int oy, int cell) {
    // Tapered metallic chrome bucket tilted forward (~24 deg) with bail handle + rainbow paint pool
    const float fCell = float(cell);
    const float shOff = 0.055f * fCell;

    auto bucketTransform = [](Vec3 p) {
        p = {p.x, p.y - 0.06f, p.z};
        return rotX(p, 0.42f);
    };

    auto sceneSdf = [&](Vec3 wp, int& outMat) {
        const Vec3 p = bucketTransform(wp);
        // Body frustum: bottom r=0.31, top r=0.41, half-height=0.36
        const float dBody = sdConeFrustumY(p, 0.31f, 0.41f, 0.36f);
        // Top rim lip torus
        const float dRim = sdTorusY({p.x, p.y - 0.355f, p.z}, 0.415f, 0.022f);
        // Recessed interior cavity near top (y = 0.27..0.40) -> paint surface at y = 0.26
        const float dPaint = sdCappedCylinderY({p.x, p.y - 0.255f, p.z}, 0.025f, 0.365f);
        // Arched wire bail handle curving above rim
        const Vec3 ph = rotX({p.x, p.y - 0.34f, p.z}, -0.52f);
        const float hRing = std::hypot(ph.x, ph.y) - 0.43f;
        float dHandle = std::hypot(hRing, ph.z) - 0.014f;
        if (ph.y < 0.0f) dHandle = std::max(dHandle, -ph.y);

        float dBest = dBody;
        outMat = 1; // chrome body
        if (dRim < dBest) { dBest = dRim; outMat = 2; }
        if (dHandle < dBest) { dBest = dHandle; outMat = 2; }
        // Carve inner rim slightly above paint so paint sits inside
        if (p.y > 0.25f && std::hypot(p.x, p.z) < 0.37f) {
            if (dPaint < dBest || p.y > 0.28f) {
                dBest = dPaint;
                outMat = 3;
            }
        }
        return dBest;
    };

    auto calcNorm = [&](Vec3 p) {
        constexpr float e = 0.003f;
        int m = 0;
        return norm3({
            sceneSdf({p.x + e, p.y, p.z}, m) - sceneSdf({p.x - e, p.y, p.z}, m),
            sceneSdf({p.x, p.y + e, p.z}, m) - sceneSdf({p.x, p.y - e, p.z}, m),
            sceneSdf({p.x, p.y, p.z + e}, m) - sceneSdf({p.x, p.y, p.z - e}, m),
        });
    };

    constexpr int kSS = 2;
    for (int y = 0; y < cell; ++y) {
        for (int x = 0; x < cell; ++x) {
            RGBA accum{};
            for (int sy = 0; sy < kSS; ++sy) {
                for (int sx = 0; sx < kSS; ++sx) {
                    const float px = float(x) + (float(sx) + 0.5f) * 0.5f;
                    const float py = float(y) + (float(sy) + 0.5f) * 0.5f;
                    const float u = (px / fCell - 0.50f) * 1.65f;
                    const float v = -(py / fCell - 0.52f) * 1.65f;

                    // Drop shadow
                    const float us = ((px - shOff) / fCell - 0.50f) * 1.65f;
                    const float vs = -((py - shOff) / fCell - 0.52f) * 1.65f;
                    int sm = 0;
                    const float dSh = sceneSdf({us, vs, 0.0f}, sm);
                    const float shA = 0.45f * (1.0f - smoothstep(-0.02f, 0.11f, dSh));
                    RGBA col{0.0f, 0.0f, 0.0f, shA};

                    float t = 0.0f;
                    bool hit = false;
                    int mat = 0;
                    for (int step = 0; step < 30; ++step) {
                        const Vec3 p{u, v, 0.85f - t};
                        const float d = sceneSdf(p, mat);
                        if (d < 0.0025f) { hit = true; break; }
                        t += d;
                        if (t > 1.75f) break;
                    }
                    if (hit) {
                        const Vec3 wp{u, v, 0.85f - t};
                        const Vec3 n = calcNorm(wp);
                        const Vec3 lp = bucketTransform(wp);
                        if (mat == 3) {
                            // Swirling rainbow liquid paint pool inside bucket
                            const float r = std::hypot(lp.x, lp.z);
                            const float sw = lp.x * 1.8f + lp.z * 1.2f + 0.25f * std::sin(r * 11.0f) + 0.4f;
                            const Vec3 alb = rainbowSpectrum(sw);
                            const Vec3 l = norm3({-0.4f, 0.7f, 0.6f});
                            const Vec3 h = norm3(add3(l, Vec3{0.0f, 0.0f, 1.0f}));
                            const float diff = 0.70f + 0.30f * std::max(0.0f, dot3(n, l));
                            const float spec = 0.30f * std::pow(std::max(0.0f, dot3(n, h)), 24.0f);
                            col = overBlend(col, RGBA{clamp01(alb.x * diff + spec),
                                                      clamp01(alb.y * diff + spec),
                                                      clamp01(alb.z * diff + spec), 1.0f});
                        } else {
                            // Anisotropic cylindrical chrome reflection bands matching Set 3 eimer
                            const float band1 = std::exp(-std::pow((n.x + 0.36f) / 0.19f, 2.0f));
                            const float band2 = std::exp(-std::pow((n.x - 0.52f) / 0.14f, 2.0f));
                            const float baseMetal = 0.26f + 0.20f * clamp01(n.y + 0.4f);
                            const float metal = clamp01(baseMetal + 0.68f * band1 + 0.52f * band2);
                            col = overBlend(col, RGBA{metal, metal, clamp01(metal * 1.01f), 1.0f});
                        }
                    }
                    accum.r += col.r;
                    accum.g += col.g;
                    accum.b += col.b;
                    accum.a += col.a;
                }
            }
            accum.r *= 0.25f;
            accum.g *= 0.25f;
            accum.b *= 0.25f;
            accum.a *= 0.25f;
            writePixel(atlas, atlasW, atlasH, ox + x, oy + y, accum);
        }
    }
}

void renderHourglass(std::vector<uint8_t>& atlas, int atlasW, int atlasH,
                     int ox, int oy, int cell) {
    // Wood top/bottom plates + twin fluted wood pillars + glass bulb + golden sand + shadow
    const float fCell = float(cell);
    const float shOff = 0.048f * fCell;

    auto sceneSdf = [&](Vec3 wp, int& outMat) {
        const Vec3 p = rotX(wp, 0.12f);
        // Top & bottom beveled wooden plates
        const float dTop = sdBox3({p.x, p.y - 0.415f, p.z}, {0.36f, 0.048f, 0.28f}) - 0.012f;
        const float dBot = sdBox3({p.x, p.y + 0.415f, p.z}, {0.36f, 0.048f, 0.28f}) - 0.012f;
        // Twin spiral-turned wooden pillars on left & right
        const float pxOff = std::abs(p.x) - 0.305f;
        const float twist = 0.008f * std::sin(p.y * 28.0f + std::atan2(p.z, pxOff) * 2.0f);
        const float dPillar = sdCappedCylinderY({pxOff, p.y, p.z}, 0.38f, 0.042f + twist);

        // Pinched glass hourglass bulb
        const float ay = std::abs(p.y);
        float dGlass = 1e6f;
        if (ay < 0.375f) {
            const float bulbR = 0.032f + 0.215f * std::pow(clamp01((ay - 0.02f) / 0.33f), 0.72f);
            dGlass = std::max(std::hypot(p.x, p.z) - bulbR, ay - 0.375f);
        }

        float dBest = std::min(dTop, dBot);
        outMat = 1; // mahogany wood
        if (dPillar < dBest) { dBest = dPillar; outMat = 2; }
        if (dGlass < dBest) { dBest = dGlass; outMat = 3; }
        return dBest;
    };

    auto calcNorm = [&](Vec3 p) {
        constexpr float e = 0.003f;
        int m = 0;
        return norm3({
            sceneSdf({p.x + e, p.y, p.z}, m) - sceneSdf({p.x - e, p.y, p.z}, m),
            sceneSdf({p.x, p.y + e, p.z}, m) - sceneSdf({p.x, p.y - e, p.z}, m),
            sceneSdf({p.x, p.y, p.z + e}, m) - sceneSdf({p.x, p.y, p.z - e}, m),
        });
    };

    constexpr int kSS = 2;
    for (int y = 0; y < cell; ++y) {
        for (int x = 0; x < cell; ++x) {
            RGBA accum{};
            for (int sy = 0; sy < kSS; ++sy) {
                for (int sx = 0; sx < kSS; ++sx) {
                    const float px = float(x) + (float(sx) + 0.5f) * 0.5f;
                    const float py = float(y) + (float(sy) + 0.5f) * 0.5f;
                    const float u = (px / fCell - 0.50f) * 1.15f;
                    const float v = -(py / fCell - 0.50f) * 1.15f;

                    const float us = ((px - shOff) / fCell - 0.50f) * 1.15f;
                    const float vs = -((py - shOff) / fCell - 0.50f) * 1.15f;
                    int sm = 0;
                    const float dSh = sceneSdf({us, vs, 0.0f}, sm);
                    const float shA = 0.44f * (1.0f - smoothstep(-0.015f, 0.08f, dSh));
                    RGBA col{0.0f, 0.0f, 0.0f, shA};

                    float t = 0.0f;
                    bool hit = false;
                    int mat = 0;
                    for (int step = 0; step < 30; ++step) {
                        const Vec3 p{u, v, 0.70f - t};
                        const float d = sceneSdf(p, mat);
                        if (d < 0.002f) { hit = true; break; }
                        t += d;
                        if (t > 1.45f) break;
                    }
                    if (hit) {
                        const Vec3 wp{u, v, 0.70f - t};
                        const Vec3 n = calcNorm(wp);
                        const Vec3 l = norm3({-0.55f, 0.45f, 0.70f});
                        const Vec3 h = norm3(add3(l, Vec3{0.0f, 0.0f, 1.0f}));
                        const float diff = 0.30f + 0.70f * std::max(0.0f, dot3(n, l));
                        const float spec = std::pow(std::max(0.0f, dot3(n, h)), 28.0f);

                        if (mat == 1 || mat == 2) {
                            // Rich mahogany wood grain
                            const float grain = 0.86f + 0.14f * std::sin(wp.x * 42.0f + wp.y * 14.0f +
                                                                         std::sin(wp.y * 9.0f) * 2.5f);
                            const RGBA wood{
                                clamp01(0.62f * grain * diff + 0.12f * spec),
                                clamp01(0.28f * grain * diff + 0.06f * spec),
                                clamp01(0.08f * grain * diff + 0.02f * spec),
                                1.0f
                            };
                            col = overBlend(col, wood);
                        } else {
                            // Glass bulb containing golden sand (top funnel + bottom mound + stream)
                            const float ay = std::abs(wp.y);
                            const float bulbR = 0.032f + 0.215f * std::pow(clamp01((ay - 0.02f) / 0.33f), 0.72f);
                            const bool topSand = (wp.y > 0.02f && wp.y < 0.22f - 0.18f * std::abs(wp.x / std::max(0.04f, bulbR)));
                            const bool botSand = (wp.y < -0.17f + 0.09f * (1.0f - clamp01(std::abs(wp.x) / std::max(0.04f, bulbR))));
                            const bool stream = (wp.y <= 0.04f && wp.y >= -0.18f && std::abs(wp.x) < 0.012f);

                            const float rim = std::pow(1.0f - std::max(0.0f, n.z), 2.2f);
                            const float glSpec = 0.68f * spec + 0.35f * rim;
                            if (topSand || botSand || stream) {
                                const float sandNoise = 0.90f + 0.10f * std::sin(wp.x * 95.0f + wp.y * 73.0f);
                                const RGBA sand{
                                    clamp01(0.88f * sandNoise * (0.55f + 0.45f * diff) + glSpec * 0.65f),
                                    clamp01(0.75f * sandNoise * (0.55f + 0.45f * diff) + glSpec * 0.65f),
                                    clamp01(0.30f * sandNoise * (0.55f + 0.45f * diff) + glSpec * 0.75f),
                                    0.94f
                                };
                                col = overBlend(col, sand);
                            } else {
                                const float gAlpha = clamp01(0.28f + 0.55f * rim + 0.50f * spec);
                                const RGBA glass{
                                    clamp01(0.55f + 0.45f * glSpec),
                                    clamp01(0.62f + 0.38f * glSpec),
                                    clamp01(0.72f + 0.28f * glSpec),
                                    gAlpha
                                };
                                col = overBlend(col, glass);
                            }
                        }
                    }
                    accum.r += col.r;
                    accum.g += col.g;
                    accum.b += col.b;
                    accum.a += col.a;
                }
            }
            accum.r *= 0.25f;
            accum.g *= 0.25f;
            accum.b *= 0.25f;
            accum.a *= 0.25f;
            writePixel(atlas, atlasW, atlasH, ox + x, oy + y, accum);
        }
    }
}

// Deterministic 2D value noise & FBM for fire/smoke explosion frames
inline float hash2(int ix, int iy) {
    uint32_t n = uint32_t(ix) * 374761393u + uint32_t(iy) * 668265263u + 1442695041u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return float((n ^ (n >> 16)) & 0xFFFFu) / 65535.0f;
}

float valueNoise(float x, float y) {
    const int ix = int(std::floor(x));
    const int iy = int(std::floor(y));
    const float fx = x - float(ix);
    const float fy = y - float(iy);
    const float ux = fx * fx * (3.0f - 2.0f * fx);
    const float uy = fy * fy * (3.0f - 2.0f * fy);
    const float a = hash2(ix, iy);
    const float b = hash2(ix + 1, iy);
    const float c = hash2(ix, iy + 1);
    const float d = hash2(ix + 1, iy + 1);
    return mixf(mixf(a, b, ux), mixf(c, d, ux), uy);
}

float fbm2(float x, float y) {
    float v = 0.0f;
    float amp = 0.5f;
    for (int i = 0; i < 4; ++i) {
        v += amp * valueNoise(x, y);
        x = x * 2.07f + 13.7f;
        y = y * 2.07f - 7.3f;
        amp *= 0.5f;
    }
    return v;
}

void renderExplosionFrame(std::vector<uint8_t>& atlas, int atlasW, int atlasH,
                          int ox, int oy, int cell, int frame) {
    const float u = float(frame) / 13.0f; // 0..1 across 14 frames
    const float maxR = 0.14f + 0.44f * std::pow(u, 0.72f);
    const float fireFade = 1.0f - smoothstep(0.38f, 0.78f, u);
    const float smokeAppear = smoothstep(0.32f, 0.65f, u);
    const float overallFade = 1.0f - smoothstep(0.75f, 1.0f, u);

    for (int y = 0; y < cell; ++y) {
        const float ny = (float(y) + 0.5f) / float(cell) - 0.5f;
        for (int x = 0; x < cell; ++x) {
            const float nx = (float(x) + 0.5f) / float(cell) - 0.5f;
            const float r = std::hypot(nx, ny);
            const float n1 = fbm2(nx * 8.5f + u * 1.4f + 3.1f, ny * 8.5f - u * 1.2f + 5.7f);
            const float n2 = fbm2(nx * 14.0f - u * 2.1f + 9.2f, ny * 14.0f + u * 1.6f + 1.4f);

            const float radial = 1.0f - smoothstep(maxR * 0.25f, maxR * 1.25f, r + (n1 - 0.5f) * 0.24f);
            const float density = clamp01(radial * (0.45f + 0.85f * n2) * overallFade);
            if (density <= 0.005f) {
                writePixel(atlas, atlasW, atlasH, ox + x, oy + y, RGBA{0, 0, 0, 0});
                continue;
            }

            // Fire palette: white-yellow hot core -> bright orange -> charred ember
            const float heat = clamp01(density * 1.35f * fireFade + 0.25f * n2 * fireFade);
            Vec3 fireCol;
            if (heat > 0.65f) {
                fireCol = {1.0f, mixf(0.65f, 0.96f, (heat - 0.65f) / 0.35f), mixf(0.15f, 0.60f, (heat - 0.65f) / 0.35f)};
            } else {
                fireCol = {mixf(0.45f, 1.0f, heat / 0.65f), mixf(0.14f, 0.62f, heat / 0.65f), 0.04f};
            }
            const float smokeShade = mixf(0.18f, 0.42f, n1);
            const Vec3 smokeCol{smokeShade, smokeShade, smokeShade * 1.02f};
            const Vec3 col{
                mixf(fireCol.x, smokeCol.x, smokeAppear * (1.0f - 0.45f * heat)),
                mixf(fireCol.y, smokeCol.y, smokeAppear * (1.0f - 0.45f * heat)),
                mixf(fireCol.z, smokeCol.z, smokeAppear * (1.0f - 0.45f * heat))
            };
            const float alpha = (frame == 0) ? clamp01(density * 0.35f) : clamp01(density * 1.15f);
            writePixel(atlas, atlasW, atlasH, ox + x, oy + y, RGBA{col.x, col.y, col.z, alpha});
        }
    }
}

void buildGlowStill(int size, std::vector<uint8_t>& px) {
    px.assign(size_t(size) * size_t(size) * 4, 0);
    const float c = 0.5f * float(size);
    const float invR = 1.0f / (0.5f * float(size));
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float dx = (float(x) + 0.5f - c) * invR;
            const float dy = (float(y) + 0.5f - c) * invR;
            const float r = std::hypot(dx, dy);
            const float ang = std::atan2(dy, dx);

            // 16-pointed royal blue burst (subtle additive halo matching Set 3 glowstill)
            const float rays = 0.5f + 0.5f * std::cos(16.0f * ang);
            const float outerR = 0.58f + 0.25f * std::pow(rays, 1.5f);
            const float innerCut = smoothstep(0.35f, 0.52f, r);
            const float outerFall = 1.0f - smoothstep(outerR * 0.45f, outerR, r);
            const float blueGlow = clamp01(innerCut * outerFall * 0.62f);

            // 16 warm orange perimeter dots offset half a tooth
            float dotGlow = 0.0f;
            for (int i = 0; i < 16; ++i) {
                const float ta = (float(i) + 0.5f) * (2.0f * kPi / 16.0f);
                const float pxD = std::cos(ta) * 0.86f;
                const float pyD = std::sin(ta) * 0.86f;
                const float d2 = (dx - pxD) * (dx - pxD) + (dy - pyD) * (dy - pyD);
                dotGlow = std::max(dotGlow, std::exp(-d2 / (0.072f * 0.072f)));
            }
            const float cr = clamp01(0.08f * blueGlow + 0.46f * dotGlow);
            const float cg = clamp01(0.22f * blueGlow + 0.20f * dotGlow);
            const float cb = clamp01(0.68f * blueGlow + 0.03f * dotGlow);
            writePixel(px, size, size, x, y, RGBA{cr, cg, cb, 1.0f});
        }
    }
}

void buildGlitzern(int w, int h, std::vector<uint8_t>& px) {
    px.assign(size_t(w) * size_t(h) * 4, 0);
    const float cx = 0.5f * float(w);
    const float cy = 0.5f * float(h);
    const float maxR = 0.5f * float(std::min(w, h));
    struct Ray { float angle; float strength; float width; };
    static constexpr Ray kRays[3] = {
        {-0.96f, 0.96f, 0.055f},
        { 0.52f, 0.72f, 0.050f},
        { 1.72f, 0.38f, 0.045f},
    };
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const float dx = (float(x) + 0.5f - cx) / maxR;
            const float dy = (float(y) + 0.5f - cy) / maxR;
            const float r = std::hypot(dx, dy);
            float lum = 0.35f * std::exp(-r * r * 18.0f);
            for (const Ray& ray : kRays) {
                const float ca = std::cos(ray.angle), sa = std::sin(ray.angle);
                const float along = std::abs(dx * ca + dy * sa);
                const float perp = std::abs(-dx * sa + dy * ca);
                const float env = std::max(0.0f, 1.0f - along * 0.92f);
                const float line = std::exp(-(perp * perp) / (ray.width * ray.width));
                lum = std::max(lum, ray.strength * env * line);
            }
            lum = clamp01(lum);
            writePixel(px, w, h, x, y, RGBA{lum, lum, lum, 1.0f});
        }
    }
}

void buildParticle(int w, int h, std::vector<uint8_t>& px) {
    px.assign(size_t(w) * size_t(h) * 4, 0);
    const float cx = 0.5f * float(w);
    const float cy = 0.5f * float(h);
    const float maxR = 0.5f * float(std::min(w, h));
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const float dx = (float(x) + 0.5f - cx) / maxR;
            const float dy = (float(y) + 0.5f - cy) / maxR;
            const float r = std::hypot(dx, dy);
            float ray = 0.0f;
            for (int k = 0; k < 3; ++k) {
                const float a = float(k) * (kPi / 3.0f) + kPi * 0.5f;
                const float ca = std::cos(a), sa = std::sin(a);
                const float along = std::abs(dx * ca + dy * sa);
                const float perp = std::abs(-dx * sa + dy * ca);
                ray = std::max(ray, std::max(0.0f, 1.0f - along * 0.92f) * std::exp(-perp * perp * 22.0f));
            }
            const float core = std::exp(-r * r * 5.2f);
            const float halo = std::exp(-r * r * 2.4f);
            const float cr = clamp01(0.95f * ray + 0.60f * core);
            const float cg = clamp01(0.92f * ray + 0.58f * core);
            const float cb = clamp01(1.00f * ray + 0.85f * halo);
            writePixel(px, w, h, x, y, RGBA{cr, cg, cb, 1.0f});
        }
    }
}

void buildCloud(int w, int h, std::vector<uint8_t>& px) {
    px.assign(size_t(w) * size_t(h) * 4, 0);
    const float sx = float(w) / 132.0f;
    const float sy = float(h) / 94.0f;
    const float s = std::min(sx, sy);

    struct Lobe { float cx, cy, r; };
    static constexpr Lobe kLobes[] = {
        {66.0f, 48.0f, 26.0f},
        {30.0f, 49.0f, 20.0f},
        {48.0f, 28.0f, 20.0f},
        {78.0f, 25.0f, 22.0f},
        {103.0f, 41.0f, 19.0f},
        {100.0f, 64.0f, 20.0f},
        {72.0f, 70.0f, 19.0f},
        {44.0f, 68.0f, 18.0f},
    };
    std::vector<float> qSdf;
    computeShapeSdfGrid(ProceduralGlyphs::ShapeId::IconQuestion, w, h, 0.0f, 0.0f, s, 3.0f, qSdf);

    for (int y = 0; y < h; ++y) {
        const float ny = (float(y) + 0.5f) / sy;
        for (int x = 0; x < w; ++x) {
            const float nx = (float(x) + 0.5f) / sx;
            float d = 1e6f;
            for (const Lobe& lb : kLobes) {
                d = std::min(d, std::hypot(nx - lb.cx, ny - lb.cy) - lb.r);
            }
            const float dPx = -d * s; // positive inside
            const float outerA = smoothstep(-0.8f, 0.8f, dPx + 1.2f * s);
            if (outerA <= 0.001f) {
                writePixel(px, w, h, x, y, RGBA{0, 0, 0, 0});
                continue;
            }
            // Crisp dark rim + bottom-right bevel shadow + clean white cloud interior
            const float rimDark = 1.0f - smoothstep(0.0f, 2.2f * s, dPx);
            const float innerShade = smoothstep(0.0f, 7.0f * s, dPx);
            const float dirShade = clamp01((nx - 66.0f) * 0.004f + (ny - 47.0f) * 0.006f);
            const float cloudLum = mixf(0.55f, 1.0f, innerShade) - 0.16f * (1.0f - innerShade) * dirShade;
            float r = mixf(cloudLum, 0.15f, rimDark * 0.78f);
            float g = mixf(cloudLum, 0.18f, rimDark * 0.78f);
            float b = mixf(clamp01(cloudLum + 0.01f), 0.22f, rimDark * 0.78f);

            const float qd = qSdf[size_t(y) * size_t(w) + size_t(x)];
            const float qA = smoothstep(-0.6f, 0.6f, qd);
            if (qA > 0.001f) {
                r = mixf(r, 0.03f, qA);
                g = mixf(g, 0.04f, qA);
                b = mixf(b, 0.06f, qA);
            }
            writePixel(px, w, h, x, y, RGBA{r, g, b, outerA});
        }
    }
}

void renderBeveledPanel(std::vector<uint8_t>& px, int w, int h, float radius,
                        ProceduralAssets::PanelKind kind) {
    px.assign(size_t(w) * size_t(h) * 4, 0);
    const float hw = float(w) * 0.5f;
    const float hh = float(h) * 0.5f;
    const float r = std::clamp(radius, 2.0f, std::min(hw, hh) - 1.0f);
    const float scale = std::clamp(std::min(float(w), float(h)) / 83.0f, 0.55f, 3.0f);
    const float strokeW = std::max(1.5f, 3.5f * scale);
    const float bevelW = std::max(2.0f, 6.0f * scale);

    Vec3 baseFill{90.0f / 255.0f, 128.0f / 255.0f, 173.0f / 255.0f};
    bool recessed = false;
    float lightBias = 0.0f;
    switch (kind) {
    case ProceduralAssets::PanelKind::Bezel:
        baseFill = {138.0f / 255.0f, 155.0f / 255.0f, 174.0f / 255.0f};
        break;
    case ProceduralAssets::PanelKind::ScorePlate:
        baseFill = {90.0f / 255.0f, 128.0f / 255.0f, 173.0f / 255.0f};
        break;
    case ProceduralAssets::PanelKind::PreviewWell:
        baseFill = {147.0f / 255.0f, 160.0f / 255.0f, 176.0f / 255.0f};
        recessed = true;
        break;
    case ProceduralAssets::PanelKind::ButtonNormal:
        baseFill = {82.0f / 255.0f, 120.0f / 255.0f, 168.0f / 255.0f};
        break;
    case ProceduralAssets::PanelKind::ButtonHover:
        baseFill = {98.0f / 255.0f, 140.0f / 255.0f, 192.0f / 255.0f};
        lightBias = 0.05f;
        break;
    case ProceduralAssets::PanelKind::ButtonPressed:
        baseFill = {68.0f / 255.0f, 102.0f / 255.0f, 146.0f / 255.0f};
        recessed = true;
        break;
    case ProceduralAssets::PanelKind::ButtonPrimary:
        baseFill = {62.0f / 255.0f, 118.0f / 255.0f, 186.0f / 255.0f};
        lightBias = 0.04f;
        break;
    case ProceduralAssets::PanelKind::ButtonDisabled:
        baseFill = {96.0f / 255.0f, 114.0f / 255.0f, 136.0f / 255.0f};
        lightBias = -0.06f;
        break;
    }

    for (int y = 0; y < h; ++y) {
        const float py = float(y) + 0.5f - hh;
        for (int x = 0; x < w; ++x) {
            const float pxC = float(x) + 0.5f - hw;
            const float d = -sdRoundBox(pxC, py, hw - 0.5f, hh - 0.5f, r); // positive inside
            const float a = smoothstep(-0.75f, 0.75f, d);
            if (a <= 0.001f) {
                writePixel(px, w, h, x, y, RGBA{0, 0, 0, 0});
                continue;
            }
            // SDF gradient for directional lighting
            const float ddx = (-sdRoundBox(pxC + 0.5f, py, hw - 0.5f, hh - 0.5f, r)) -
                              (-sdRoundBox(pxC - 0.5f, py, hw - 0.5f, hh - 0.5f, r));
            const float ddy = (-sdRoundBox(pxC, py + 0.5f, hw - 0.5f, hh - 0.5f, r)) -
                              (-sdRoundBox(pxC, py - 0.5f, hw - 0.5f, hh - 0.5f, r));
            const float gn = std::hypot(ddx, ddy);
            const float nx = gn > 1e-4f ? (ddx / gn) : 0.0f;
            const float ny = gn > 1e-4f ? (ddy / gn) : 0.0f;
            // Inward normal points toward top-left if nx+ny > 0; flip for recessed wells
            const float tlWeight = (recessed ? -1.0f : 1.0f) * (nx * 0.707f + ny * 0.707f);

            const float rimT = 1.0f - smoothstep(0.0f, strokeW, d);
            const float bevelT = smoothstep(strokeW * 0.65f, strokeW + bevelW, d);
            const float innerRim = (1.0f - bevelT) * (1.0f - rimT);

            // Subtle vertical gloss across interior fill
            const float vGrad = (0.5f - (py / std::max(1.0f, float(h)))) * 0.06f;
            float cr = baseFill.x + lightBias + vGrad;
            float cg = baseFill.y + lightBias + vGrad;
            float cb = baseFill.z + lightBias + vGrad;

            if (innerRim > 0.001f) {
                const float hi = clamp01(0.5f + 0.5f * tlWeight);
                const Vec3 hiCol{0.76f, 0.82f, 0.90f};
                const Vec3 loCol{0.25f, 0.34f, 0.45f};
                cr = mixf(cr, mixf(loCol.x, hiCol.x, hi), innerRim * 0.82f);
                cg = mixf(cg, mixf(loCol.y, hiCol.y, hi), innerRim * 0.82f);
                cb = mixf(cb, mixf(loCol.z, hiCol.z, hi), innerRim * 0.82f);
            }
            if (rimT > 0.001f) {
                const Vec3 rimDark{0.14f, 0.18f, 0.24f};
                const Vec3 rimMid{0.40f, 0.46f, 0.54f};
                const float outerFade = 1.0f - smoothstep(0.0f, strokeW * 0.55f, d);
                cr = mixf(cr, mixf(rimDark.x, rimMid.x, outerFade), rimT);
                cg = mixf(cg, mixf(rimDark.y, rimMid.y, outerFade), rimT);
                cb = mixf(cb, mixf(rimDark.z, rimMid.z, outerFade), rimT);
            }
            writePixel(px, w, h, x, y, RGBA{cr, cg, cb, a});
        }
    }
}

void renderAudioMedallion(std::vector<uint8_t>& px, int size, ProceduralAssets::AudioIconKind kind) {
    px.assign(size_t(size) * size_t(size) * 4, 0);
    const bool sound = (kind == ProceduralAssets::AudioIconKind::SoundOn ||
                        kind == ProceduralAssets::AudioIconKind::SoundOff);
    const bool enabled = (kind == ProceduralAssets::AudioIconKind::SoundOn ||
                          kind == ProceduralAssets::AudioIconKind::MusicOn);
    const ProceduralGlyphs::ShapeId iconId =
        sound ? ProceduralGlyphs::ShapeId::IconSound : ProceduralGlyphs::ShapeId::IconMusic;
    const ProceduralGlyphs::VecShape& sh = ProceduralGlyphs::kShapes[int(iconId)];
    const float iconScale = float(size) / float(std::max<int>(1, sh.w));
    std::vector<float> iconSdf;
    computeShapeSdfGrid(iconId, size, size, 0.0f, 0.0f, iconScale, 3.0f, iconSdf);

    const float c = float(size) * 0.5f;
    const float outerR = 0.488f * float(size);
    const float rimW = std::max(1.8f, 0.068f * float(size));

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float dx = float(x) + 0.5f - c;
            const float dy = float(y) + 0.5f - c;
            const float r = std::hypot(dx, dy);
            const float a = smoothstep(-0.75f, 0.75f, outerR - r);
            if (a <= 0.001f) {
                writePixel(px, size, size, x, y, RGBA{0, 0, 0, 0});
                continue;
            }
            const float ang = -(dx + dy) / std::max(1.0f, r * 1.414f); // +1 top-left, -1 bottom-right
            const float dir = enabled ? -ang : ang; // enabled dish is recessed, disabled is raised

            const float rimBand = smoothstep(outerR - rimW * 1.6f, outerR - rimW * 0.3f, r);
            const float outerEdge = smoothstep(outerR - 1.5f, outerR, r);

            // Base disc gradient
            float discLum = 0.54f + 0.14f * (-(dx + dy) / std::max(1.0f, float(size))) * (enabled ? -1.0f : 1.0f);
            float cr = discLum * 0.85f;
            float cg = discLum * 0.96f;
            float cb = clamp01(discLum * 1.12f);

            // Specular highlight / shadow rim around circumference
            const float rimShift = 0.24f * dir * rimBand;
            cr = clamp01(cr + rimShift - 0.34f * outerEdge);
            cg = clamp01(cg + rimShift - 0.34f * outerEdge);
            cb = clamp01(cb + rimShift - 0.30f * outerEdge);

            if (enabled) {
                // Soft inner glow around enabled medallion
                const float centerGlow = 0.10f * std::exp(-(r * r) / (outerR * outerR * 0.38f));
                cr = clamp01(cr + centerGlow * 0.7f);
                cg = clamp01(cg + centerGlow * 0.9f);
                cb = clamp01(cb + centerGlow * 1.1f);
            }

            const float id = iconSdf[size_t(y) * size_t(size) + size_t(x)];
            const float iconA = smoothstep(-0.65f, 0.65f, id);
            if (iconA > 0.001f) {
                if (enabled) {
                    cr = mixf(cr, 0.76f, iconA);
                    cg = mixf(cg, 0.86f, iconA);
                    cb = mixf(cb, 0.98f, iconA);
                } else {
                    cr = mixf(cr, 0.16f, iconA);
                    cg = mixf(cg, 0.28f, iconA);
                    cb = mixf(cb, 0.44f, iconA);
                }
            }
            writePixel(px, size, size, x, y, RGBA{cr, cg, cb, a});
        }
    }
}

void renderBlueCaptionSdf(const std::vector<float>& sdf, int w, int h, float scale,
                          std::vector<uint8_t>& px, float glowMult = 1.0f) {
    px.assign(size_t(w) * size_t(h) * 4, 0);
    const float glowW = std::max(1.4f, 3.4f * scale * glowMult);
    const float bevelW = std::max(1.0f, 2.0f * scale);
    for (int y = 0; y < h; ++y) {
        const float fy = float(y) / std::max(1.0f, float(h));
        for (int x = 0; x < w; ++x) {
            const size_t idx = size_t(y) * size_t(w) + size_t(x);
            const float d = sdf[idx];
            if (d < -glowW - 1.0f) continue;

            // Soft white outer glow halo
            const float haloA = clamp01(1.0f - smoothstep(0.0f, glowW, -d));
            RGBA out{0.96f, 0.98f, 1.0f, haloA * 0.82f};

            const float bodyA = smoothstep(-0.65f, 0.65f, d);
            if (bodyA > 0.001f) {
                const float dL = sdf[size_t(y) * size_t(w) + size_t(std::max(0, x - 1))];
                const float dR = sdf[size_t(y) * size_t(w) + size_t(std::min(w - 1, x + 1))];
                const float dU = sdf[size_t(std::max(0, y - 1)) * size_t(w) + size_t(x)];
                const float dD = sdf[size_t(std::min(h - 1, y + 1)) * size_t(w) + size_t(x)];
                auto hp = [&](float v) { return smoothstep(0.0f, bevelW, v); };
                const Vec3 n = norm3({-(hp(dR) - hp(dL)), -(hp(dD) - hp(dU)), 1.0f});
                const Vec3 l = norm3({-0.5f, -0.5f, 0.7f});
                const float diff = 0.66f + 0.42f * std::max(0.0f, dot3(n, l));
                const float innerEdge = (1.0f - smoothstep(0.0f, bevelW * 0.85f, d));
                const float cr = clamp01(mixf(0.10f, 0.04f, fy) * diff - 0.04f * innerEdge);
                const float cg = clamp01(mixf(0.56f, 0.36f, fy) * diff - 0.12f * innerEdge);
                const float cb = clamp01(mixf(1.00f, 0.88f, fy) * diff - 0.10f * innerEdge);
                out = overBlend(out, RGBA{cr, cg, cb, bodyA});
            }
            writePixel(px, w, h, x, y, out);
        }
    }
}

void drawStarGlint(std::vector<uint8_t>& px, int w, int h, float cx, float cy, float radius) {
    const int x0 = std::max(0, int(std::floor(cx - radius)));
    const int x1 = std::min(w - 1, int(std::ceil(cx + radius)));
    const int y0 = std::max(0, int(std::floor(cy - radius)));
    const int y1 = std::min(h - 1, int(std::ceil(cy + radius)));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float dx = (float(x) + 0.5f - cx) / radius;
            const float dy = (float(y) + 0.5f - cy) / radius;
            const float r = std::hypot(dx, dy);
            if (r > 1.0f) continue;
            float ray = 0.0f;
            for (int k = 0; k < 3; ++k) {
                const float a = float(k) * (kPi / 3.0f) + 0.12f;
                const float ca = std::cos(a), sa = std::sin(a);
                const float along = std::abs(dx * ca + dy * sa);
                const float perp = std::abs(-dx * sa + dy * ca);
                ray = std::max(ray, std::max(0.0f, 1.0f - along) * std::exp(-perp * perp * 38.0f));
            }
            const float core = std::exp(-r * r * 14.0f);
            const float lum = clamp01(ray * 0.92f + core * 0.85f);
            if (lum <= 0.01f) continue;
            uint8_t* p = px.data() + (size_t(y) * size_t(w) + size_t(x)) * 4;
            const float da = float(p[3]) / 255.0f;
            const RGBA dst{float(p[0]) / 255.0f, float(p[1]) / 255.0f, float(p[2]) / 255.0f, da};
            const RGBA res = overBlend(dst, RGBA{1.0f, 1.0f, 1.0f, lum});
            writePixel(px, w, h, x, y, res);
        }
    }
}

void renderTitleStyleSdf(const std::vector<float>& sdf, const std::vector<float>& shSdf,
                         int w, int h, float scale, std::vector<uint8_t>& px) {
    px.assign(size_t(w) * size_t(h) * 4, 0);
    const float strokeW = std::max(1.3f, 2.5f * scale);
    const float shBlur = std::max(1.4f, 3.0f * scale);
    const float dilate = 0.45f * scale;

    for (int y = 0; y < h; ++y) {
        const float fy = float(y) / std::max(1.0f, float(h));
        for (int x = 0; x < w; ++x) {
            const size_t idx = size_t(y) * size_t(w) + size_t(x);
            const float d = sdf[idx] + dilate;
            const float dSh = shSdf[idx] + dilate;

            const float shA = 0.48f * smoothstep(-shBlur, shBlur * 0.55f, dSh + strokeW * 0.85f);
            RGBA out{0.08f, 0.11f, 0.16f, shA};

            const float strokeA = smoothstep(-0.65f, 0.65f, d + strokeW);
            if (strokeA > 0.001f) {
                out = overBlend(out, RGBA{0.97f, 0.98f, 1.0f, strokeA});
            }

            const float bodyA = smoothstep(-0.65f, 0.65f, d);
            if (bodyA > 0.001f) {
                const float r = mixf(0.45f, 0.30f, fy);
                const float g = mixf(0.56f, 0.42f, fy);
                const float b = mixf(0.71f, 0.58f, fy);
                out = overBlend(out, RGBA{r, g, b, bodyA});
            }
            writePixel(px, w, h, x, y, out);
        }
    }
}

void overlayMiniJoker(std::vector<uint8_t>& px, int w, int h, float cx, float cy, float rad) {
    const float shCx = cx + rad * 0.25f;
    const float shCy = cy + rad * 0.25f;
    const int x0 = std::max(0, int(std::floor(cx - rad * 1.6f)));
    const int x1 = std::min(w - 1, int(std::ceil(cx + rad * 1.8f)));
    const int y0 = std::max(0, int(std::floor(cy - rad * 1.6f)));
    const int y1 = std::min(h - 1, int(std::ceil(cy + rad * 1.8f)));

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float pxC = float(x) + 0.5f;
            const float pyC = float(y) + 0.5f;
            const float dSh = std::hypot(pxC - shCx, pyC - shCy);
            const float shA = 0.45f * (1.0f - smoothstep(rad * 0.7f, rad * 1.35f, dSh));
            RGBA src{0.0f, 0.0f, 0.0f, shA};
            const float dx = (pxC - cx) / rad;
            const float dy = (pyC - cy) / rad;
            const float r2 = dx * dx + dy * dy;
            if (r2 < 1.0f) {
                const float nz = std::sqrt(std::max(0.0f, 1.0f - r2));
                const float band = (dx * 0.72f + dy * 0.70f) * 1.08f + 0.52f;
                const Vec3 lit = shadeSphereNormal({dx, dy, nz}, rainbowSpectrum(band), false);
                const float spA = smoothstep(-0.55f, 0.65f, (1.0f - std::sqrt(r2)) * rad);
                src = overBlend(src, RGBA{lit.x, lit.y, lit.z, spA});
            }
            if (src.a <= 0.002f) continue;
            uint8_t* p = px.data() + (size_t(y) * size_t(w) + size_t(x)) * 4;
            const RGBA dst{float(p[0]) / 255.0f, float(p[1]) / 255.0f,
                           float(p[2]) / 255.0f, float(p[3]) / 255.0f};
            writePixel(px, w, h, x, y, overBlend(dst, src));
        }
    }
}

void renderStackedTitleLogo(int w, int h, std::vector<uint8_t>& px) {
    const float sx = float(w) / 287.0f;
    const float sy = float(h) / 170.0f;
    const float s = std::min(sx, sy);
    const float shOff = 3.2f * s;
    std::vector<float> sdf, shSdf;
    computeTwoPartSdfGrid(ProceduralGlyphs::ShapeId::TitleArcade, 0.0f, 0.0f,
                          ProceduralGlyphs::ShapeId::TitleLines, 0.0f, 82.0f * sy,
                          w, h, s, 6.0f * s, sdf);
    computeTwoPartSdfGrid(ProceduralGlyphs::ShapeId::TitleArcade, shOff, shOff,
                          ProceduralGlyphs::ShapeId::TitleLines, shOff, 82.0f * sy + shOff,
                          w, h, s, 8.0f * s, shSdf);
    renderTitleStyleSdf(sdf, shSdf, w, h, s, px);
    overlayMiniJoker(px, w, h, 123.5f * sx, 94.5f * sy, 8.6f * s);
    drawStarGlint(px, w, h, 46.0f * sx, 25.0f * sy, 24.0f * s);
    drawStarGlint(px, w, h, 224.0f * sx, 138.0f * sy, 20.0f * s);
}

void renderInlineTitleLogo(int w, int h, std::vector<uint8_t>& px) {
    // Tight cropped bounding box: Arcade occupies roughly x=[30..258], y=[14..78] (228x64),
    // Lines occupies x=[62..228], y=[4..68] (166x64). Arrange horizontally with mini joker!
    const float s = float(h) / 74.0f;
    const float shOff = 2.8f * s;
    const float arcadeOffX = -26.0f * s;
    const float arcadeOffY = -6.0f * s;
    const float linesOffX = 236.0f * s - 56.0f * s;
    const float linesOffY = -2.0f * s;

    std::vector<float> sdf, shSdf;
    computeTwoPartSdfGrid(ProceduralGlyphs::ShapeId::TitleArcade, arcadeOffX, arcadeOffY,
                          ProceduralGlyphs::ShapeId::TitleLines, linesOffX, linesOffY,
                          w, h, s, 6.0f * s, sdf);
    computeTwoPartSdfGrid(ProceduralGlyphs::ShapeId::TitleArcade, arcadeOffX + shOff, arcadeOffY + shOff,
                          ProceduralGlyphs::ShapeId::TitleLines, linesOffX + shOff, linesOffY + shOff,
                          w, h, s, 8.0f * s, shSdf);
    renderTitleStyleSdf(sdf, shSdf, w, h, s, px);
    overlayMiniJoker(px, w, h, 242.0f * s, 21.0f * s, 7.8f * s);
    drawStarGlint(px, w, h, 20.0f * s, 18.0f * s, 18.0f * s);
    drawStarGlint(px, w, h, float(w) - 18.0f * s, float(h) - 18.0f * s, 16.0f * s);
}

void renderGameOverBanner(int w, int h, std::vector<uint8_t>& px) {
    const float sx = float(w) / 320.0f;
    const float sy = float(h) / 119.0f;
    const float s = std::min(sx, sy);
    const float shOff = 3.2f * s;

    std::vector<float> sdf, shSdf;
    computeShapeSdfGrid(ProceduralGlyphs::ShapeId::GameOver, w, h, 0.0f, 4.0f * sy, s, 6.0f * s, sdf);
    computeShapeSdfGrid(ProceduralGlyphs::ShapeId::GameOver, w, h, shOff, 4.0f * sy + shOff, s, 8.0f * s, shSdf);

    // Paint subtle Blue Star backdrop gradient so framed dialog box looks complete
    px.assign(size_t(w) * size_t(h) * 4, 0);
    for (int y = 0; y < h; ++y) {
        const float fy = float(y) / float(h);
        for (int x = 0; x < w; ++x) {
            const float fx = float(x) / float(w);
            writePixel(px, w, h, x, y, RGBA{
                mixf(0.68f, 0.45f, fy * 0.6f + fx * 0.4f),
                mixf(0.76f, 0.56f, fy * 0.6f + fx * 0.4f),
                mixf(0.86f, 0.72f, fy * 0.6f + fx * 0.4f),
                1.0f
            });
        }
    }

    // Rainbow curved swoosh beneath text
    for (int y = int(68.0f * sy); y < int(104.0f * sy); ++y) {
        const float ny = float(y) / sy;
        for (int x = int(4.0f * sx); x < int(312.0f * sx); ++x) {
            const float nx = float(x) / sx;
            const float u = (nx - 158.0f) / 152.0f;
            const float arcY = 86.0f - 10.0f * u * u;
            const float halfThick = 4.6f * std::max(0.0f, 1.0f - u * u * 0.92f);
            const float dy = std::abs(ny - arcY);
            const float a = smoothstep(halfThick + 1.2f, halfThick * 0.35f, dy);
            if (a <= 0.002f) continue;
            const Vec3 rc = rainbowSpectrum(u * 0.42f + 0.52f);
            uint8_t* p = px.data() + (size_t(y) * size_t(w) + size_t(x)) * 4;
            const RGBA dst{float(p[0]) / 255.0f, float(p[1]) / 255.0f, float(p[2]) / 255.0f, 1.0f};
            writePixel(px, w, h, x, y, overBlend(dst, RGBA{rc.x, rc.y, rc.z, a}));
        }
    }

    std::vector<uint8_t> textPx;
    renderTitleStyleSdf(sdf, shSdf, w, h, s, textPx);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = (size_t(y) * size_t(w) + size_t(x)) * 4;
            const float ta = float(textPx[i + 3]) / 255.0f;
            if (ta <= 0.002f) continue;
            const RGBA dst{float(px[i]) / 255.0f, float(px[i + 1]) / 255.0f, float(px[i + 2]) / 255.0f, 1.0f};
            const RGBA src{float(textPx[i]) / 255.0f, float(textPx[i + 1]) / 255.0f,
                           float(textPx[i + 2]) / 255.0f, ta};
            writePixel(px, w, h, x, y, overBlend(dst, src));
        }
    }
    drawStarGlint(px, w, h, 36.0f * sx, 22.0f * sy, 18.0f * s);
    drawStarGlint(px, w, h, 184.0f * sx, 20.0f * sy, 20.0f * s);
    drawStarGlint(px, w, h, 300.0f * sx, 20.0f * sy, 16.0f * s);
}

void buildFontAtlas(float fontScale, std::vector<uint8_t>& px, int& outW, int& outH,
                    std::map<char, SDL_FRect>& outChars) {
    // Same layout geometry as Set 3 bluestar_fonts.tga (421x107 top strip, y=0..50)
    static constexpr struct {
        char ch;
        ProceduralGlyphs::ShapeId id;
        int x0, y0, x1, y1;
    } kFontMap[12] = {
        {'0', ProceduralGlyphs::ShapeId::Font0,     0, 0,  37, 50},
        {'1', ProceduralGlyphs::ShapeId::Font1,    36, 0,  58, 50},
        {'2', ProceduralGlyphs::ShapeId::Font2,    58, 0,  91, 50},
        {'3', ProceduralGlyphs::ShapeId::Font3,    92, 0, 125, 50},
        {'4', ProceduralGlyphs::ShapeId::Font4,   126, 0, 161, 50},
        {'5', ProceduralGlyphs::ShapeId::Font5,   161, 0, 195, 50},
        {'6', ProceduralGlyphs::ShapeId::Font6,   195, 0, 229, 50},
        {'7', ProceduralGlyphs::ShapeId::Font7,   229, 0, 260, 50},
        {'8', ProceduralGlyphs::ShapeId::Font8,   261, 0, 294, 50},
        {'9', ProceduralGlyphs::ShapeId::Font9,   293, 0, 328, 50},
        {':', ProceduralGlyphs::ShapeId::FontColon, 329, 0, 349, 50},
        {'x', ProceduralGlyphs::ShapeId::FontX,   351, 0, 379, 50},
    };

    outW = std::max(1, int(std::lround(421.0f * fontScale)));
    outH = std::max(1, int(std::lround(54.0f * fontScale)));
    px.assign(size_t(outW) * size_t(outH) * 4, 0);
    outChars.clear();
    outChars[' '] = SDL_FRect{388.0f * fontScale, 4.0f * fontScale, 25.0f * fontScale, 45.0f * fontScale};

    for (const auto& g : kFontMap) {
        const int gx = int(std::lround(float(g.x0) * fontScale));
        const int gy = int(std::lround(float(g.y0) * fontScale));
        const int gw = std::max(1, int(std::lround(float(g.x1 - g.x0) * fontScale)));
        const int gh = std::max(1, int(std::lround(float(g.y1 - g.y0) * fontScale)));
        std::vector<float> sdf;
        computeShapeSdfGrid(g.id, gw, gh, 0.0f, 0.0f, fontScale, 4.5f * fontScale, sdf);
        std::vector<uint8_t> cellPx;
        renderBlueCaptionSdf(sdf, gw, gh, fontScale, cellPx, 0.62f);
        for (int y = 0; y < gh; ++y) {
            for (int x = 0; x < gw; ++x) {
                const size_t si = (size_t(y) * size_t(gw) + size_t(x)) * 4;
                if (cellPx[si + 3] == 0) continue;
                const int dx = gx + x;
                const int dy = gy + y;
                if (dx >= 0 && dy >= 0 && dx < outW && dy < outH) {
                    const size_t di = (size_t(dy) * size_t(outW) + size_t(dx)) * 4;
                    if (cellPx[si + 3] >= px[di + 3]) {
                        px[di + 0] = cellPx[si + 0];
                        px[di + 1] = cellPx[si + 1];
                        px[di + 2] = cellPx[si + 2];
                        px[di + 3] = cellPx[si + 3];
                    }
                }
            }
        }
        outChars[g.ch] = SDL_FRect{float(gx), float(gy), float(gw), float(gh)};
    }
}

void addLayoutSprite(AlsLayout& L, const std::string& name, float x, float y, float w, float h,
                     float logW, float logH, SpriteSheet sheet) {
    Sprite s;
    s.src = SDL_FRect{x, y, w, h};
    s.logicalW = logW;
    s.logicalH = logH;
    s.valid = true;
    s.sheet = sheet;
    L.sprites[name] = s;
}

} // namespace

namespace ProceduralAssets {

ChromeCache::~ChromeCache() {
    clear();
}

void ChromeCache::clear() {
    for (auto& kv : cache_) {
        if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
    }
    cache_.clear();
    lastRenderer_ = nullptr;
}

SDL_Texture* ChromeCache::insertCached(const std::string& key, SDL_Renderer* renderer,
                                       const uint8_t* rgba, int w, int h) {
    if (!renderer || !rgba || w <= 0 || h <= 0) return nullptr;
    if (lastRenderer_ != renderer) {
        clear();
        lastRenderer_ = renderer;
    }
    if (cache_.size() > 96) {
        clear();
        lastRenderer_ = renderer;
    }
    SDL_Texture* tex = createTex(renderer, rgba, w, h, SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_BLEND);
    if (!tex) return nullptr;
    cache_[key] = Texture{tex, w, h};
    return tex;
}

SDL_Texture* ChromeCache::panelTexture(SDL_Renderer* renderer, PanelKind kind,
                                       int pxW, int pxH, float radiusPx) {
    pxW = std::max(4, pxW);
    pxH = std::max(4, pxH);
    const int radQ = int(std::lround(radiusPx * 2.0f));
    const std::string key = "P#" + std::to_string(int(kind)) + "#" +
                            std::to_string(pxW) + "x" + std::to_string(pxH) + "#" +
                            std::to_string(radQ);
    if (lastRenderer_ == renderer) {
        if (auto it = cache_.find(key); it != cache_.end()) return it->second.tex;
    }
    std::vector<uint8_t> rgba;
    renderBeveledPanel(rgba, pxW, pxH, radiusPx, kind);
    return insertCached(key, renderer, rgba.data(), pxW, pxH);
}

void ChromeCache::captionAspectSize(CaptionKind kind, float& outW, float& outH) {
    switch (kind) {
    case CaptionKind::Score:            outW = 156.0f; outH = 62.0f; break;
    case CaptionKind::NextBallsStacked: outW = 111.0f; outH = 84.0f; break;
    case CaptionKind::NextBallsInline:  outW = 210.0f; outH = 44.0f; break;
    case CaptionKind::TimeLeft:         outW = 244.0f; outH = 58.0f; break;
    case CaptionKind::TitleStacked:     outW = 287.0f; outH = 170.0f; break;
    case CaptionKind::TitleInline:      outW = 416.0f; outH = 74.0f; break;
    }
}

SDL_Texture* ChromeCache::captionTexture(SDL_Renderer* renderer, CaptionKind kind, int pxW, int pxH) {
    pxW = std::max(8, pxW);
    pxH = std::max(8, pxH);
    const std::string key = "C#" + std::to_string(int(kind)) + "#" +
                            std::to_string(pxW) + "x" + std::to_string(pxH);
    if (lastRenderer_ == renderer) {
        if (auto it = cache_.find(key); it != cache_.end()) return it->second.tex;
    }
    std::vector<uint8_t> rgba;
    if (kind == CaptionKind::TitleStacked) {
        renderStackedTitleLogo(pxW, pxH, rgba);
    } else if (kind == CaptionKind::TitleInline) {
        renderInlineTitleLogo(pxW, pxH, rgba);
    } else if (kind == CaptionKind::NextBallsStacked) {
        const float sx = float(pxW) / 111.0f;
        const float sy = float(pxH) / 84.0f;
        const float s = std::min(sx, sy);
        std::vector<float> sdf;
        computeTwoPartSdfGrid(ProceduralGlyphs::ShapeId::CapNext, 0.0f, 0.0f,
                              ProceduralGlyphs::ShapeId::CapBalls, 0.0f, 41.0f * sy,
                              pxW, pxH, s, 4.5f * s, sdf);
        renderBlueCaptionSdf(sdf, pxW, pxH, s, rgba);
    } else if (kind == CaptionKind::NextBallsInline) {
        const float s = float(pxH) / 44.0f;
        std::vector<float> sdf;
        computeTwoPartSdfGrid(ProceduralGlyphs::ShapeId::CapNext, -6.0f * s, 1.0f * s,
                              ProceduralGlyphs::ShapeId::CapBalls, 102.0f * s, 1.0f * s,
                              pxW, pxH, s, 4.5f * s, sdf);
        renderBlueCaptionSdf(sdf, pxW, pxH, s, rgba);
    } else {
        const ProceduralGlyphs::ShapeId id =
            (kind == CaptionKind::Score) ? ProceduralGlyphs::ShapeId::CapScore
                                         : ProceduralGlyphs::ShapeId::CapTime;
        const ProceduralGlyphs::VecShape& sh = ProceduralGlyphs::kShapes[int(id)];
        const float s = std::min(float(pxW) / float(sh.w), float(pxH) / float(sh.h));
        std::vector<float> sdf;
        computeShapeSdfGrid(id, pxW, pxH, 0.0f, 0.0f, s, 4.5f * s, sdf);
        renderBlueCaptionSdf(sdf, pxW, pxH, s, rgba);
    }
    return insertCached(key, renderer, rgba.data(), pxW, pxH);
}

SDL_Texture* ChromeCache::audioButtonTexture(SDL_Renderer* renderer, AudioIconKind kind, int pxSize) {
    pxSize = std::max(12, pxSize);
    const std::string key = "A#" + std::to_string(int(kind)) + "#" + std::to_string(pxSize);
    if (lastRenderer_ == renderer) {
        if (auto it = cache_.find(key); it != cache_.end()) return it->second.tex;
    }
    std::vector<uint8_t> rgba;
    renderAudioMedallion(rgba, pxSize, kind);
    return insertCached(key, renderer, rgba.data(), pxSize, pxSize);
}

bool buildSet(SDL_Renderer* renderer, int sizeSet, float scale, SynthesizedSet& out) {
    if (!renderer) return false;
    sizeSet = std::clamp(sizeSet, 1, 3);
    const float packScale = std::clamp(scale, 1.0f, 4.0f);

    AlsLayout& L = out.layout;
    L = AlsLayout{};
    L.sizeSet = sizeSet;
    L.prefix = "set" + std::to_string(sizeSet) + "_";

    if (sizeSet == 3) {
        L.backgroundW = 1273;
        L.backgroundH = 890;
        L.cell = 80;
        L.boardX = 333;
        L.boardY = 116;
        L.previewX = 1165;
        L.previewY = 195;
        L.previewGap = 10;
        L.scoreX = 162;
        L.scoreY = 310;
        L.scoreCaptionX = 78;
        L.scoreCaptionY = 198;
        L.timeX = 161;
        L.timeY = 480;
        L.timeCaptionX = 28;
        L.timeCaptionY = 367;
        L.timeBewellX = 25;
        L.timeBewellY = 430;
        L.timeBewellScale = 1.0f;
        L.previewCaptionX = 1107;
        L.previewCaptionY = 35;
        L.titleX = 8;
        L.titleY = 10;
        L.soundButtonX = 42;
        L.soundButtonY = 758;
        L.musicButtonX = 162;
        L.musicButtonY = 758;
        L.ballSfx1OffsetX = -7;
        L.ballSfx1OffsetY = -7;
        L.hintOfferX = 952;
        L.hintOfferY = 60;
        L.particleSteps = 10;
        L.cloudStartScale = 0.89f;
        L.cloudEndScale = 0.60f;
    } else if (sizeSet == 2) {
        L.backgroundW = 913;
        L.backgroundH = 638;
        L.cell = 57;
        L.boardX = 242;
        L.boardY = 85;
        L.previewX = 838;
        L.previewY = 140;
        L.previewGap = 7;
        L.scoreX = 111;
        L.scoreY = 222;
        L.scoreCaptionX = 54;
        L.scoreCaptionY = 145;
        L.timeX = 111;
        L.timeY = 342;
        L.timeCaptionX = 20;
        L.timeCaptionY = 265;
        L.timeBewellX = 15;
        L.timeBewellY = 306;
        L.timeBewellScale = 0.717f;
        L.previewCaptionX = 790;
        L.previewCaptionY = 28;
        L.titleX = 5;
        L.titleY = 7;
        L.soundButtonX = 50;
        L.soundButtonY = 555;
        L.musicButtonX = 135;
        L.musicButtonY = 555;
        L.ballSfx1OffsetX = -4;
        L.ballSfx1OffsetY = -4;
        L.hintOfferX = 667;
        L.hintOfferY = 42;
        L.particleSteps = 5;
        L.cloudStartScale = 0.60f;
        L.cloudEndScale = 0.40f;
    } else {
        L.timeBewellScale = 0.454f;
    }

    L.bgTL = SDL_Color{175, 185, 198, 255};
    L.bgTR = SDL_Color{108, 138, 174, 255};
    L.bgBL = SDL_Color{112, 132, 155, 255};
    L.bgBR = SDL_Color{55, 77, 101, 255};

    // High-DPI resolution multiplier relative to Set 3 layout sheet coordinates.
    const float setRatio = (sizeSet == 1) ? 0.454f : (sizeSet == 2 ? 0.717f : 1.0f);
    const float effSheetScale = std::max(1.0f, packScale * setRatio);
    L.sheetScaleX = effSheetScale;
    L.sheetScaleY = effSheetScale;

    // 1. Build 6x7 Balls & Specials Atlas at crisp physical cell resolution.
    const int cellPx = std::max(36, int(std::lround(float(L.cell) * packScale)));
    const int atlasW = cellPx * 6;
    const int atlasH = cellPx * 7;
    std::vector<uint8_t> atlasPx(size_t(atlasW) * size_t(atlasH) * 4, 0);

    // 0:black, 1:blue, 2:red, 3:white, 4:yellow, 5:green, 6:orange, 7:lblue, 8:purple
    struct RegPos { const char* name; int col, row, colorIdx; };
    static constexpr RegPos kRegPos[9] = {
        {"yellow", 0, 0, 4},
        {"white",  1, 0, 3},
        {"green",  5, 0, 5},
        {"red",    0, 1, 2},
        {"purple", 1, 1, 8},
        {"orange", 2, 1, 6},
        {"lblue",  3, 1, 7},
        {"black",  5, 1, 0},
        {"blue",   5, 2, 1},
    };
    const float fLogCell = float(L.cell);
    for (const auto& rp : kRegPos) {
        renderBallTile(atlasPx, atlasW, rp.col * cellPx, rp.row * cellPx, cellPx,
                       BallStyle::Regular, rp.colorIdx, 0);
        addLayoutSprite(L, rp.name, float(rp.col * cellPx), float(rp.row * cellPx),
                        float(cellPx), float(cellPx), fLogCell, fLogCell, SpriteSheet::Balls);
    }

    struct TwoPos { const char* name; int col, row, c1, c2; };
    static constexpr TwoPos kTwoPos[3] = {
        {"twocolorredorange",   2, 0, 2, 6},
        {"twocolorgreenyellow", 3, 0, 5, 4},
        {"twocolorbluewhite",   4, 0, 1, 3},
    };
    for (const auto& tp : kTwoPos) {
        renderBallTile(atlasPx, atlasW, tp.col * cellPx, tp.row * cellPx, cellPx,
                       BallStyle::TwoColor, tp.c1, tp.c2);
        addLayoutSprite(L, tp.name, float(tp.col * cellPx), float(tp.row * cellPx),
                        float(cellPx), float(cellPx), fLogCell, fLogCell, SpriteSheet::Balls);
    }

    renderBallTile(atlasPx, atlasW, 4 * cellPx, 1 * cellPx, cellPx, BallStyle::Joker, 0, 0);
    addLayoutSprite(L, "joker", float(4 * cellPx), float(1 * cellPx),
                    float(cellPx), float(cellPx), fLogCell, fLogCell, SpriteSheet::Balls);

    renderVectorBadgePiece(atlasPx, atlasW, atlasH, 0 * cellPx, 2 * cellPx, cellPx,
                           ProceduralGlyphs::ShapeId::Piece3x, true);
    addLayoutSprite(L, "3x", 0.0f, float(2 * cellPx), float(cellPx), float(cellPx),
                    fLogCell, fLogCell, SpriteSheet::Balls);

    renderVectorBadgePiece(atlasPx, atlasW, atlasH, 1 * cellPx, 2 * cellPx, cellPx,
                           ProceduralGlyphs::ShapeId::Piece6x, true);
    addLayoutSprite(L, "6x", float(1 * cellPx), float(2 * cellPx), float(cellPx), float(cellPx),
                    fLogCell, fLogCell, SpriteSheet::Balls);

    renderVectorBadgePiece(atlasPx, atlasW, atlasH, 2 * cellPx, 2 * cellPx, cellPx,
                           ProceduralGlyphs::ShapeId::Piece9x, true);
    addLayoutSprite(L, "9x", float(2 * cellPx), float(2 * cellPx), float(cellPx), float(cellPx),
                    fLogCell, fLogCell, SpriteSheet::Balls);

    renderDynamite(atlasPx, atlasW, atlasH, 3 * cellPx, 2 * cellPx, cellPx);
    addLayoutSprite(L, "dynamite", float(3 * cellPx), float(2 * cellPx), float(cellPx), float(cellPx),
                    fLogCell, fLogCell, SpriteSheet::Balls);

    renderPaintBucket(atlasPx, atlasW, atlasH, 4 * cellPx, 2 * cellPx, cellPx);
    addLayoutSprite(L, "eimer", float(4 * cellPx), float(2 * cellPx), float(cellPx), float(cellPx),
                    fLogCell, fLogCell, SpriteSheet::Balls);

    renderEmptyTile(atlasPx, atlasW, atlasH, 0, 3 * cellPx, cellPx, false);
    addLayoutSprite(L, "empty", 0.0f, float(3 * cellPx), float(cellPx), float(cellPx),
                    fLogCell, fLogCell, SpriteSheet::Balls);

    renderEmptyTile(atlasPx, atlasW, atlasH, 4 * cellPx, 6 * cellPx, cellPx, true);
    addLayoutSprite(L, "emptyhigh", float(4 * cellPx), float(6 * cellPx), float(cellPx), float(cellPx),
                    fLogCell, fLogCell, SpriteSheet::Balls);

    for (int i = 0; i < 14; ++i) {
        const int col = (i + 1) % 6;
        const int row = 3 + (i + 1) / 6;
        renderExplosionFrame(atlasPx, atlasW, atlasH, col * cellPx, row * cellPx, cellPx, i);
        addLayoutSprite(L, "explosion" + std::to_string(i), float(col * cellPx), float(row * cellPx),
                        float(cellPx), float(cellPx), fLogCell, fLogCell, SpriteSheet::Balls);
    }

    renderHourglass(atlasPx, atlasW, atlasH, 3 * cellPx, 5 * cellPx, cellPx);
    addLayoutSprite(L, "hourglass", float(3 * cellPx), float(5 * cellPx), float(cellPx), float(cellPx),
                    fLogCell, fLogCell, SpriteSheet::Balls);

    static constexpr int kPropCells[5][2] = {{4, 5}, {5, 5}, {0, 6}, {1, 6}, {2, 6}};
    for (int i = 0; i < 5; ++i) {
        const int col = kPropCells[i][0];
        const int row = kPropCells[i][1];
        renderPropellerFrame(atlasPx, atlasW, atlasH, col * cellPx, row * cellPx, cellPx, i);
        addLayoutSprite(L, "propeller" + std::to_string(i), float(col * cellPx), float(row * cellPx),
                        float(cellPx), float(cellPx), fLogCell, fLogCell, SpriteSheet::Balls);
    }

    renderVectorBadgePiece(atlasPx, atlasW, atlasH, 3 * cellPx, 6 * cellPx, cellPx,
                           ProceduralGlyphs::ShapeId::PieceMagnet, false);
    addLayoutSprite(L, "magnet", float(3 * cellPx), float(6 * cellPx), float(cellPx), float(cellPx),
                    fLogCell, fLogCell, SpriteSheet::Balls);

    out.balls.tex = createTex(renderer, atlasPx.data(), atlasW, atlasH, SDL_SCALEMODE_LINEAR);
    out.balls.w = atlasW;
    out.balls.h = atlasH;

    // 2. Build Bitmap Font Atlas (0-9 : x) at crisp scaled resolution.
    const float fontScale = std::max(0.75f, effSheetScale);
    L.fontScaleX = fontScale;
    L.fontScaleY = fontScale;
    std::vector<uint8_t> fontPx;
    int fontW = 0, fontH = 0;
    buildFontAtlas(fontScale, fontPx, fontW, fontH, L.fontChars);
    out.font.tex = createTex(renderer, fontPx.data(), fontW, fontH, SDL_SCALEMODE_LINEAR);
    out.font.w = fontW;
    out.font.h = fontH;

    // 3. Build Stacked Title Texture ("Arcade Lines") for Baked / legacy paths.
    {
        const int tw = std::max(120, int(std::lround(287.0f * effSheetScale)));
        const int th = std::max(70, int(std::lround(170.0f * effSheetScale)));
        std::vector<uint8_t> tPx;
        renderStackedTitleLogo(tw, th, tPx);
        out.title.tex = createTex(renderer, tPx.data(), tw, th, SDL_SCALEMODE_LINEAR);
        out.title.w = tw;
        out.title.h = th;
        addLayoutSprite(L, "title0", 0.0f, 0.0f, float(tw), float(th),
                        287.0f * setRatio, 170.0f * setRatio, SpriteSheet::Title);
    }

    // 4. Register logical HUD sprite dimensions for GameView metrics & fallback lookups.
    addLayoutSprite(L, "scorecaption0", 0, 0, 156.0f * effSheetScale, 62.0f * effSheetScale,
                    156.0f * setRatio, 62.0f * setRatio, SpriteSheet::Background);
    addLayoutSprite(L, "previewcaption0", 0, 0, 111.0f * effSheetScale, 84.0f * effSheetScale,
                    111.0f * setRatio, 84.0f * setRatio, SpriteSheet::Background);
    addLayoutSprite(L, "timecaption0", 0, 0, 244.0f * effSheetScale, 58.0f * effSheetScale,
                    244.0f * setRatio, 58.0f * setRatio, SpriteSheet::Background);
    addLayoutSprite(L, "soundbutton_enabled", 0, 0, 85.0f * effSheetScale, 85.0f * effSheetScale,
                    85.0f * setRatio, 85.0f * setRatio, SpriteSheet::Background);
    addLayoutSprite(L, "soundbutton_disabled", 0, 0, 85.0f * effSheetScale, 85.0f * effSheetScale,
                    85.0f * setRatio, 85.0f * setRatio, SpriteSheet::Background);
    addLayoutSprite(L, "musicbutton_enabled", 0, 0, 85.0f * effSheetScale, 85.0f * effSheetScale,
                    85.0f * setRatio, 85.0f * setRatio, SpriteSheet::Background);
    addLayoutSprite(L, "musicbutton_disabled", 0, 0, 85.0f * effSheetScale, 85.0f * effSheetScale,
                    85.0f * setRatio, 85.0f * setRatio, SpriteSheet::Background);

    // 5. Additive VFX & Hint Cloud.
    {
        const int gs = std::max(42, int(std::lround(100.0f * effSheetScale)));
        std::vector<uint8_t> gPx;
        buildGlowStill(gs, gPx);
        out.glow.tex = createTex(renderer, gPx.data(), gs, gs, SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_ADD);
        out.glow.w = gs;
        out.glow.h = gs;
    }
    {
        const int gw = std::max(25, int(std::lround(50.0f * effSheetScale)));
        const int gh = std::max(24, int(std::lround(48.0f * effSheetScale)));
        std::vector<uint8_t> zPx;
        buildGlitzern(gw, gh, zPx);
        out.glitzern.tex = createTex(renderer, zPx.data(), gw, gh, SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_ADD);
        out.glitzern.w = gw;
        out.glitzern.h = gh;
    }
    {
        const int pw = std::max(13, int(std::lround(13.0f * effSheetScale)));
        const int ph = std::max(14, int(std::lround(14.0f * effSheetScale)));
        std::vector<uint8_t> pPx;
        buildParticle(pw, ph, pPx);
        out.particle.tex = createTex(renderer, pPx.data(), pw, ph, SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_ADD);
        out.particle.w = pw;
        out.particle.h = ph;
    }
    {
        const int cw = std::max(132, int(std::lround(132.0f * effSheetScale)));
        const int ch = std::max(94, int(std::lround(94.0f * effSheetScale)));
        std::vector<uint8_t> cPx;
        buildCloud(cw, ch, cPx);
        out.cloud.tex = createTex(renderer, cPx.data(), cw, ch, SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_BLEND);
        out.cloud.w = cw;
        out.cloud.h = ch;
    }

    // 6. Game Over banner.
    {
        const int gw = std::max(320, int(std::lround(320.0f * std::min(packScale, 2.0f))));
        const int gh = std::max(119, int(std::lround(119.0f * std::min(packScale, 2.0f))));
        std::vector<uint8_t> goPx;
        renderGameOverBanner(gw, gh, goPx);
        out.gameOver.tex = createTex(renderer, goPx.data(), gw, gh, SDL_SCALEMODE_LINEAR);
        out.gameOver.w = gw;
        out.gameOver.h = gh;
    }

    return out.balls.tex != nullptr;
}

} // namespace ProceduralAssets
