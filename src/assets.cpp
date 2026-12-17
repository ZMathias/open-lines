#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "assets.h"
#include "procedural_assets.h"

#include <vorbis/vorbisfile.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct Image {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> px;
};

struct DibItem {
    std::string name;
    std::string alpha;
    std::string dibres;
    std::string collection;
    SDL_FRect src{0, 0, 0, 0};
    SpriteSheet sheet = SpriteSheet::None;
};

struct AnimInfo {
    std::string source;
    int steps = 0;
    int startScale = 0;
    int endScale = 0;
    bool hasStartScale = false;
    bool hasEndScale = false;
};

struct AlsDoc {
    std::map<std::string, std::string> strings;
    std::vector<DibItem> dibs;
    std::vector<DibItem> alphas;
    std::map<char, SDL_FRect> fontChars;
    std::map<std::string, AnimInfo> anims;
    std::map<std::string, std::string> jpgAlphas;
    std::map<std::string, int> transformedScales;
    std::string alphaRes;
    std::string ballDibres;
    std::string sheetDibres;
    std::string titleDibres;
    std::string fontDibres;
    std::string fontAlphares;
};

std::string readText(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::vector<uint8_t> readBytes(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {});
}

bool fileExists(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return f.good();
}

std::string toLower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string attr(const std::string& tag, const std::string& name) {
    size_t pos = 0;
    while (pos < tag.size()) {
        const size_t p = tag.find(name, pos);
        if (p == std::string::npos) return {};
        if (p > 0 && !std::isspace(static_cast<unsigned char>(tag[p - 1]))) {
            pos = p + name.size();
            continue;
        }
        size_t eq = p + name.size();
        while (eq < tag.size() && std::isspace(static_cast<unsigned char>(tag[eq]))) ++eq;
        if (eq >= tag.size() || tag[eq] != '=') {
            pos = p + name.size();
            continue;
        }
        size_t q = eq + 1;
        while (q < tag.size() && std::isspace(static_cast<unsigned char>(tag[q]))) ++q;
        if (q >= tag.size()) return {};
        const char quote = tag[q];
        if (quote != '"' && quote != '\'') return {};
        ++q;
        const size_t e = tag.find(quote, q);
        if (e == std::string::npos) return {};
        return tag.substr(q, e - q);
    }
    return {};
}

SDL_FRect parseCoords(const std::string& s) {
    SDL_FRect r{0, 0, 0, 0};
    int v[4] = {0, 0, 0, 0};
    size_t pos = 0;
    for (int i = 0; i < 4 && pos < s.size(); ++i) {
        const size_t comma = s.find(',', pos);
        const std::string part = s.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
        try { v[i] = std::stoi(part); } catch (...) { v[i] = 0; }
        if (comma == std::string::npos) break;
        pos = comma + 1;
    }
    r.x = float(v[0]);
    r.y = float(v[1]);
    r.w = float(std::max(0, v[2] - v[0]));
    r.h = float(std::max(0, v[3] - v[1]));
    return r;
}

std::string stripExt(std::string s) {
    const size_t p = s.rfind('.');
    if (p != std::string::npos) s.resize(p);
    return s;
}

// Normalize both the names stored in the .als and the names used by the game
// to a skin-independent form: "set3_twocolorredorange.jpg" -> "twocolorredorange".
std::string normalizeName(std::string s) {
    s = stripExt(std::move(s));
    for (const char* prefix : {"set1_", "set2_", "set3_"}) {
        const std::string p(prefix);
        if (s.rfind(p, 0) == 0) {
            s.erase(0, p.size());
            break;
        }
    }
    return s;
}

bool loadImage(const std::string& path, Image& out) {
    std::vector<uint8_t> bytes = readBytes(path);
    if (bytes.empty()) return false;
    int w = 0, h = 0, comp = 0;
    stbi_uc* data = stbi_load_from_memory(bytes.data(), int(bytes.size()), &w, &h, &comp, 4);
    if (!data) return false;
    out.w = w;
    out.h = h;
    out.px.assign(data, data + size_t(w) * h * 4);
    stbi_image_free(data);
    return true;
}

SDL_Texture* makeTexture(SDL_Renderer* r, const uint8_t* px, int w, int h,
                         SDL_ScaleMode scaleMode = SDL_SCALEMODE_NEAREST) {
    if (!r || !px || w <= 0 || h <= 0) return nullptr;
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t) return nullptr;
    SDL_UpdateTexture(t, nullptr, px, w * 4);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, scaleMode);
    return t;
}

Texture loadTextureFile(SDL_Renderer* r, const std::string& path,
                        SDL_ScaleMode scaleMode = SDL_SCALEMODE_LINEAR,
                        SDL_BlendMode blendMode = SDL_BLENDMODE_BLEND) {
    Image img;
    if (!loadImage(path, img)) return {};
    Texture out;
    out.tex = makeTexture(r, img.px.data(), img.w, img.h, scaleMode);
    if (!out.tex) return {};
    out.w = img.w;
    out.h = img.h;
    SDL_SetTextureBlendMode(out.tex, blendMode);
    return out;
}

#ifndef __ANDROID__
// Bilinear resize used only for the set1/set2 backgrounds, which the original
// builds by scaling the set3 layout sheet once at load time.
Image resizeBilinear(const Image& src, int w, int h) {
    Image out;
    out.w = w;
    out.h = h;
    out.px.assign(size_t(w) * h * 4, 0);
    if (src.w <= 0 || src.h <= 0 || w <= 0 || h <= 0) return out;

    for (int y = 0; y < h; ++y) {
        const float fy = (float(y) + 0.5f) * float(src.h) / float(h) - 0.5f;
        int y0 = int(std::floor(fy));
        const float ty = fy - float(y0);
        int y1 = y0 + 1;
        y0 = std::clamp(y0, 0, src.h - 1);
        y1 = std::clamp(y1, 0, src.h - 1);
        for (int x = 0; x < w; ++x) {
            const float fx = (float(x) + 0.5f) * float(src.w) / float(w) - 0.5f;
            int x0 = int(std::floor(fx));
            const float tx = fx - float(x0);
            int x1 = x0 + 1;
            x0 = std::clamp(x0, 0, src.w - 1);
            x1 = std::clamp(x1, 0, src.w - 1);

            const uint8_t* p00 = src.px.data() + (size_t(y0) * src.w + x0) * 4;
            const uint8_t* p10 = src.px.data() + (size_t(y0) * src.w + x1) * 4;
            const uint8_t* p01 = src.px.data() + (size_t(y1) * src.w + x0) * 4;
            const uint8_t* p11 = src.px.data() + (size_t(y1) * src.w + x1) * 4;
            uint8_t* dst = out.px.data() + (size_t(y) * w + x) * 4;
            for (int c = 0; c < 4; ++c) {
                const float a = float(p00[c]) * (1.0f - tx) + float(p10[c]) * tx;
                const float b = float(p01[c]) * (1.0f - tx) + float(p11[c]) * tx;
                dst[c] = uint8_t(std::clamp(a * (1.0f - ty) + b * ty, 0.0f, 255.0f));
            }
        }
    }
    return out;
}
#endif

int getInt(const std::map<std::string, std::string>& strings,
           const std::string& key, int fallback) {
    auto it = strings.find(key);
    if (it == strings.end()) return fallback;
    try { return std::stoi(it->second); } catch (...) { return fallback; }
}

void parseCollections(const std::string& als, const std::string& tag,
                      bool alphaCollection, AlsDoc& doc) {
    const std::string openTag = "<" + tag + " ";
    const std::string itemTag = "<" + tag + "item";
    size_t pos = 0;
    while ((pos = als.find(openTag, pos)) != std::string::npos) {
        const size_t tagEnd = als.find('>', pos);
        if (tagEnd == std::string::npos) break;
        const std::string open = als.substr(pos, tagEnd - pos + 1);
        const std::string dibres = attr(open, "dibres");
        const std::string alphares = attr(open, "alphares");
        const std::string collection = attr(open, "name");

        if (alphaCollection) {
            if (doc.alphaRes.empty()) doc.alphaRes = alphares;
        } else if (dibres.find("balls") != std::string::npos) {
            if (doc.ballDibres.empty()) doc.ballDibres = dibres;
        } else if (dibres.find("schriftzug") != std::string::npos) {
            if (doc.titleDibres.empty()) doc.titleDibres = dibres;
        } else if (dibres.find("background") != std::string::npos) {
            if (doc.sheetDibres.empty()) doc.sheetDibres = dibres;
        }

        size_t bodyEnd = als.find("</" + tag + ">", tagEnd);
        if (bodyEnd == std::string::npos) bodyEnd = als.size();
        size_t ip = tagEnd + 1;
        while ((ip = als.find(itemTag, ip)) != std::string::npos && ip < bodyEnd) {
            const size_t itemEnd = als.find('>', ip);
            if (itemEnd == std::string::npos) break;
            const std::string item = als.substr(ip, itemEnd - ip + 1);
            DibItem d;
            d.name = normalizeName(attr(item, "name"));
            d.alpha = normalizeName(attr(item, "alpha"));
            d.dibres = dibres;
            d.collection = collection;
            d.src = parseCoords(attr(item, "coords"));
            if (dibres.find("balls") != std::string::npos) d.sheet = SpriteSheet::Balls;
            else if (dibres.find("schriftzug") != std::string::npos) d.sheet = SpriteSheet::Title;
            else if (dibres.find("background") != std::string::npos) d.sheet = SpriteSheet::Background;
            if (!d.name.empty() && d.src.w > 0 && d.src.h > 0) {
                if (alphaCollection) doc.alphas.push_back(std::move(d));
                else doc.dibs.push_back(std::move(d));
            }
            ip = itemEnd + 1;
        }
        pos = bodyEnd + 1;
    }
}

void parseFont(const std::string& als, AlsDoc& doc) {
    const size_t pos = als.find("<fontres ");
    if (pos == std::string::npos) return;
    const size_t tagEnd = als.find('>', pos);
    if (tagEnd == std::string::npos) return;
    const std::string open = als.substr(pos, tagEnd - pos + 1);
    doc.fontDibres = attr(open, "dibres");
    doc.fontAlphares = attr(open, "alphares");

    size_t bodyEnd = als.find("</fontres>", tagEnd);
    if (bodyEnd == std::string::npos) bodyEnd = als.size();
    size_t ip = tagEnd + 1;
    while ((ip = als.find("<fontchar", ip)) != std::string::npos && ip < bodyEnd) {
        const size_t itemEnd = als.find('>', ip);
        if (itemEnd == std::string::npos) break;
        const std::string item = als.substr(ip, itemEnd - ip + 1);
        std::string name = attr(item, "name");
        const SDL_FRect src = parseCoords(attr(item, "coords"));
        if (!name.empty() && src.w > 0 && src.h > 0) {
            char c = name[0];
            if (c == '_') c = ' ';
            doc.fontChars[c] = src;
        }
        ip = itemEnd + 1;
    }
}

void setPixel(std::vector<uint8_t>& px, int w, int h, int x, int y,
              uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    uint8_t* p = px.data() + (size_t(y) * w + x) * 4;
    p[0] = r; p[1] = g; p[2] = b; p[3] = a;
}

void fillCircle(std::vector<uint8_t>& px, int w, int h, int cx, int cy, int radius,
                uint8_t r, uint8_t g, uint8_t b) {
    for (int y = cy - radius; y <= cy + radius; ++y) {
        for (int x = cx - radius; x <= cx + radius; ++x) {
            const int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= radius * radius) {
                const float d = std::sqrt(float(dx * dx + dy * dy)) / float(radius);
                const uint8_t a = uint8_t(std::clamp(1.0f - std::max(0.0f, d - 0.75f) * 4.0f, 0.0f, 1.0f) * 255);
                setPixel(px, w, h, x, y, r, g, b, a);
            }
        }
    }
}

bool loadOgg(const std::string& path, SoundData& out) {
    OggVorbis_File vf;
    if (ov_fopen(path.c_str(), &vf) != 0) return false;

    vorbis_info* vi = ov_info(&vf, -1);
    if (!vi) { ov_clear(&vf); return false; }
    out.channels = vi->channels;
    out.rate = int(vi->rate);

    float** pcm = nullptr;
    int bitstream = 0;
    for (;;) {
        const long frames = ov_read_float(&vf, &pcm, 4096, &bitstream);
        if (frames <= 0) break;
        for (long i = 0; i < frames; ++i) {
            if (out.channels >= 2) {
                out.pcm.push_back(pcm[0][i]);
                out.pcm.push_back(pcm[1][i]);
            } else {
                out.pcm.push_back(pcm[0][i]);
                out.pcm.push_back(pcm[0][i]);
            }
        }
    }
    ov_clear(&vf);
    return !out.pcm.empty();
}

void addSprite(AlsLayout& l, const std::string& name, int x, int y, int w, int h,
               SpriteSheet sheet = SpriteSheet::Balls) {
    Sprite s;
    s.src = SDL_FRect{float(x), float(y), float(w), float(h)};
    s.valid = true;
    s.sheet = sheet;
    l.sprites[normalizeName(name)] = s;
}

} // namespace

Assets::Assets() = default;

Assets::~Assets() {
    destroy();
}

void Assets::shutdown() {
    destroy();
}

void Assets::destroySetVisuals() {
    if (background_.tex) SDL_DestroyTexture(background_.tex);
    if (sheet_.tex) SDL_DestroyTexture(sheet_.tex);
    if (balls_.tex) SDL_DestroyTexture(balls_.tex);
    if (font_.tex) SDL_DestroyTexture(font_.tex);
    if (title_.tex) SDL_DestroyTexture(title_.tex);
    if (glitzern_.tex) SDL_DestroyTexture(glitzern_.tex);
    if (glow_.tex) SDL_DestroyTexture(glow_.tex);
    if (particle_.tex) SDL_DestroyTexture(particle_.tex);
    if (cloud_.tex) SDL_DestroyTexture(cloud_.tex);
    if (chromeCache_) chromeCache_->clear();
    background_ = {};
    sheet_ = {};
    balls_ = {};
    font_ = {};
    title_ = {};
    glitzern_ = {};
    glow_ = {};
    particle_ = {};
    cloud_ = {};
}

void Assets::destroySharedVisuals() {
    if (splash_.tex) SDL_DestroyTexture(splash_.tex);
    if (gameOver_.tex) SDL_DestroyTexture(gameOver_.tex);
    for (auto& [k, t] : hintImages_) {
        if (t.tex) SDL_DestroyTexture(t.tex);
    }
    hintImages_.clear();
    for (Texture& t : tutorialPages_) {
        if (t.tex) SDL_DestroyTexture(t.tex);
        t = {};
    }
    for (Texture& t : personalArt_) {
        if (t.tex) SDL_DestroyTexture(t.tex);
        t = {};
    }
    splash_ = {};
    gameOver_ = {};
}

void Assets::destroy() {
    destroySetVisuals();
    destroySharedVisuals();
    sounds_.clear();
    musicData_.clear();
    originalArt_ = false;
    proceduralMode_ = false;
    proceduralScale_ = 1.0f;
    renderer_ = nullptr;
}

Sprite Assets::sprite(const std::string& name) const {
    auto it = layout_.sprites.find(normalizeName(name));
    if (it != layout_.sprites.end()) return it->second;
    return {};
}

SDL_Texture* Assets::textureFor(const Sprite& s) const {
    switch (s.sheet) {
    case SpriteSheet::Balls: return balls_.tex;
    case SpriteSheet::Background: return sheet_.tex;
    case SpriteSheet::Title: return title_.tex;
    default: return nullptr;
    }
}

const SoundData* Assets::sound(const std::string& name) const {
    auto it = sounds_.find(name);
    return it == sounds_.end() ? nullptr : &it->second;
}

const Texture* Assets::hintImage(const std::string& key) const {
    auto it = hintImages_.find(toLower(key));
    return it == hintImages_.end() ? nullptr : &it->second;
}

Sprite Assets::hintSprite(const std::string& key) const {
    if (Sprite direct = sprite(key); direct.valid) return direct;
    static constexpr struct {
        const char* hintKey;
        const char* spriteName;
    } kAliases[] = {
        {"twocolor", "twocolorgreenyellow"},
        {"bucket", "eimer"},
        {"multi", "3x"},
        {"fan", "propeller0"},
    };
    const std::string lower = toLower(key);
    for (const auto& entry : kAliases) {
        if (lower == entry.hintKey) {
            return sprite(entry.spriteName);
        }
    }
    return {};
}

const Texture& Assets::tutorialPage(int index) const {
    static const Texture empty{};
    if (index < 0 || index >= int(tutorialPages_.size())) return empty;
    return tutorialPages_[size_t(index)];
}

const Texture& Assets::personalArt(int index) const {
    static const Texture empty{};
    if (index < 0 || index >= int(personalArt_.size())) return empty;
    return personalArt_[size_t(index)];
}

bool Assets::load(SDL_Renderer* renderer, const std::string& dataDir, std::string* error,
                  int maxWidth, int maxHeight, int preferredSet, bool procedural,
                  float proceduralScale) {
    // Reloading a different graphics size must not leak the old textures or
    // leave stale SoundData pointers in the audio mixer.
    destroy();
    renderer_ = renderer;
    dataDir_ = dataDir;
    if (!chromeCache_) {
        chromeCache_ = std::make_unique<ProceduralAssets::ChromeCache>();
    }
    if (procedural) {
        if (!dataDir_.empty()) {
            loadSharedAux(renderer, dataDir_);
        }
        proceduralMode_ = loadProceduralSet(renderer, preferredSet, maxWidth, maxHeight, proceduralScale);
        if (!proceduralMode_) {
            makePlaceholder(renderer);
            if (error) *error = "Failed to build procedural graphics; using placeholder art.";
        } else if (error) {
            *error = "";
        }
        return true;
    }
    originalArt_ = loadOriginal(renderer, dataDir, maxWidth, maxHeight, preferredSet);
    if (!originalArt_) {
        destroy();
        makePlaceholder(renderer);
        if (error) *error = "Original assets not found; using placeholder art.";
    } else if (error) {
        *error = "";
    }
    return true;
}

bool Assets::setProceduralMode(SDL_Renderer* renderer, bool procedural, int preferredSet,
                               int maxWidth, int maxHeight, float proceduralScale) {
    if (!renderer) return false;
    renderer_ = renderer;
    if (!chromeCache_) {
        chromeCache_ = std::make_unique<ProceduralAssets::ChromeCache>();
    }
    if (procedural) {
        if (sounds_.empty() && musicData_.empty() && !dataDir_.empty()) {
            loadSharedAux(renderer, dataDir_);
        }
        originalArt_ = false;
        proceduralMode_ = loadProceduralSet(renderer, preferredSet, maxWidth, maxHeight, proceduralScale);
        return proceduralMode_;
    }

    proceduralMode_ = false;
    destroySetVisuals();
    if (gameOver_.tex) {
        SDL_DestroyTexture(gameOver_.tex);
        gameOver_ = {};
    }
    if (!dataDir_.empty() && loadSetVisuals(renderer, dataDir_, maxWidth, maxHeight, preferredSet)) {
        originalArt_ = true;
        Image gameOver;
        if (loadImage(dataDir_ + "/resources/gameover.jpg", gameOver)) {
            gameOver_.tex = makeTexture(renderer, gameOver.px.data(), gameOver.w, gameOver.h,
                                        SDL_SCALEMODE_LINEAR);
            gameOver_.w = gameOver.w;
            gameOver_.h = gameOver.h;
        }
        if (sounds_.empty() && musicData_.empty()) {
            loadSharedAux(renderer, dataDir_);
        }
        return true;
    }
    originalArt_ = false;
    makePlaceholder(renderer);
    return false;
}

bool Assets::ensureProceduralScale(SDL_Renderer* renderer, float scale) {
    if (!proceduralMode_ || !renderer) return false;
    const float clamped = std::clamp(scale, 1.0f, 3.0f);
    const float q = (clamped <= 1.25f) ? 1.0f : (clamped <= 1.75f ? 1.5f : (clamped <= 2.4f ? 2.0f : 3.0f));
    if (std::abs(q - proceduralScale_) < 0.05f) return false;
    renderer_ = renderer;
    return loadProceduralSet(renderer, layout_.sizeSet, 0, 0, q);
}

bool Assets::loadProceduralSet(SDL_Renderer* renderer, int preferredSet,
                               int maxWidth, int maxHeight, float scale) {
    int targetSet = (preferredSet >= 1 && preferredSet <= 3) ? preferredSet : 0;
    if (targetSet == 0) {
        struct Cand { int set, w, h; };
        static constexpr Cand cands[3] = {{3, 1273, 890}, {2, 913, 638}, {1, 578, 404}};
        if (maxWidth > 0 && maxHeight > 0) {
            for (const auto& c : cands) {
                if (c.w <= maxWidth && c.h <= maxHeight) {
                    targetSet = c.set;
                    break;
                }
            }
        }
        if (targetSet == 0) targetSet = (maxWidth > 0 && maxHeight > 0) ? 1 : 3;
    }
    const float clamped = std::clamp(scale, 1.0f, 3.0f);
    const float q = (clamped <= 1.25f) ? 1.0f : (clamped <= 1.75f ? 1.5f : (clamped <= 2.4f ? 2.0f : 3.0f));

    ProceduralAssets::SynthesizedSet synth;
    if (!ProceduralAssets::buildSet(renderer, targetSet, q, synth)) {
        return false;
    }

    destroySetVisuals();
    if (gameOver_.tex) {
        SDL_DestroyTexture(gameOver_.tex);
        gameOver_ = {};
    }
    layout_ = std::move(synth.layout);
    background_ = synth.background;
    sheet_ = synth.sheet;
    balls_ = synth.balls;
    font_ = synth.font;
    title_ = synth.title;
    glitzern_ = synth.glitzern;
    glow_ = synth.glow;
    particle_ = synth.particle;
    cloud_ = synth.cloud;
    gameOver_ = synth.gameOver;
    proceduralScale_ = q;
    return true;
}

bool Assets::reloadGraphicsSet(SDL_Renderer* renderer, int preferredSet) {
    if (!renderer) return false;
    if (proceduralMode_) {
        if (preferredSet >= 1 && preferredSet <= 3 && layout_.sizeSet == preferredSet) {
            return true;
        }
        renderer_ = renderer;
        return loadProceduralSet(renderer, preferredSet, 0, 0, proceduralScale_);
    }
    if (!originalArt_ || dataDir_.empty()) return false;
    if (preferredSet >= 1 && preferredSet <= 3 && layout_.sizeSet == preferredSet) {
        return true;
    }
    renderer_ = renderer;
    return loadSetVisuals(renderer, dataDir_, 0, 0, preferredSet);
}

bool Assets::loadSetVisuals(SDL_Renderer* renderer, const std::string& dir,
                            int maxWidth, int maxHeight, int preferredSet) {
    struct Candidate { int set; const char* als; int w; int h; };
    static const Candidate candidates[] = {
        {3, "/resources/Blue Star_Set3.als", 1273, 890},
        {2, "/resources/Blue Star_Set2.als", 913, 638},
        {1, "/resources/Blue Star_Set1.als", 578, 404},
    };
    constexpr int candidateCount = int(sizeof(candidates) / sizeof(candidates[0]));
    int order[candidateCount] = {0, 1, 2};
    if (preferredSet == 1) {
        order[0] = 2; order[1] = 1; order[2] = 0;
    } else if (preferredSet == 2) {
        order[0] = 1; order[1] = 0; order[2] = 2;
    }
    const std::string resDir = dir + "/resources/";

    auto parseDoc = [](const std::string& text, AlsDoc& out) {
        out = AlsDoc{};
        size_t pos = 0;
        while ((pos = text.find("<string ", pos)) != std::string::npos) {
            const size_t end = text.find('>', pos);
            if (end == std::string::npos) break;
            const std::string tag = text.substr(pos, end - pos + 1);
            const std::string key = attr(tag, "key");
            const std::string value = attr(tag, "value");
            if (!key.empty() && !value.empty()) out.strings[key] = value;
            pos = end + 1;
        }
        pos = 0;
        while ((pos = text.find("<jpgres ", pos)) != std::string::npos) {
            const size_t end = text.find('>', pos);
            if (end == std::string::npos) break;
            const std::string tag = text.substr(pos, end - pos + 1);
            const std::string name = attr(tag, "name");
            const std::string alpha = attr(tag, "alpha");
            if (!name.empty() && !alpha.empty()) out.jpgAlphas[name] = alpha;
            pos = end + 1;
        }
        pos = 0;
        while ((pos = text.find("<transformanimation ", pos)) != std::string::npos) {
            const size_t end = text.find('>', pos);
            if (end == std::string::npos) break;
            const std::string tag = text.substr(pos, end - pos + 1);
            const std::string name = attr(tag, "name");
            if (!name.empty()) {
                AnimInfo info;
                info.source = attr(tag, "source");
                const std::string stepsVal = attr(tag, "steps");
                if (!stepsVal.empty()) {
                    try { info.steps = std::stoi(stepsVal); } catch (...) {}
                }
                const std::string startVal = attr(tag, "startscale");
                if (!startVal.empty()) {
                    try {
                        info.startScale = std::stoi(startVal);
                        info.hasStartScale = true;
                    } catch (...) {}
                }
                const std::string endVal = attr(tag, "endscale");
                if (!endVal.empty()) {
                    try {
                        info.endScale = std::stoi(endVal);
                        info.hasEndScale = true;
                    } catch (...) {}
                }
                out.anims[name] = std::move(info);
            }
            pos = end + 1;
        }
        pos = 0;
        while ((pos = text.find("<transformedres ", pos)) != std::string::npos) {
            const size_t end = text.find('>', pos);
            if (end == std::string::npos) break;
            const std::string tag = text.substr(pos, end - pos + 1);
            const std::string name = toLower(attr(tag, "name"));
            const std::string scaleVal = attr(tag, "scale");
            if (!name.empty() && !scaleVal.empty()) {
                try { out.transformedScales[name] = std::stoi(scaleVal); } catch (...) {}
            }
            pos = end + 1;
        }
        parseCollections(text, "dibcollection", false, out);
        parseCollections(text, "alphacollection", true, out);
        parseFont(text, out);
    };

    auto chooseName = [](const std::string& explicitName, const std::string& fallback) {
        return explicitName.empty() ? fallback : explicitName;
    };
    auto resolveFiles = [&](const AlsDoc& d, int set, std::string& ballFile,
                            std::string& alphaFile, std::string& sheetFile,
                            std::string& fontFile, std::string& fontAlphaFile,
                            std::string& titleFile) {
        const std::string suffix = std::to_string(set);
        ballFile = chooseName(d.ballDibres, "bluestar_set" + suffix + "_balls.tga");
        alphaFile = chooseName(d.alphaRes, "bluestar_set" + suffix + "_alphas.tga");
        sheetFile = chooseName(d.sheetDibres, "bluestar_set3_background.tga");
        fontFile = chooseName(d.fontDibres, "bluestar_fonts.tga");
        fontAlphaFile = chooseName(d.fontAlphares, "bluestar_set3_A_fonts.tga");
        titleFile = chooseName(d.titleDibres, "bluestar_schriftzug.tga");
    };
    auto haveRequiredFiles = [&](const std::string& ballFile, const std::string& alphaFile,
                                 const std::string& sheetFile, const std::string& fontFile,
                                 const std::string& fontAlphaFile) {
        return fileExists(resDir + ballFile) && fileExists(resDir + alphaFile) &&
               fileExists(resDir + sheetFile) && fileExists(resDir + fontFile) &&
               fileExists(resDir + fontAlphaFile);
    };

    // Pass 0 honours the display budget, pass 1 ignores it and walks from the
    // smallest set upward so an undersized display still gets coherent art.
    AlsDoc doc;
    std::string als;
    int sizeSet = 0;
    for (int pass = 0; pass < 2 && sizeSet == 0; ++pass) {
        for (int i = 0; i < candidateCount; ++i) {
            const Candidate& c = candidates[pass == 0 ? order[i] : candidateCount - 1 - i];
            if (pass == 0 && maxWidth > 0 && maxHeight > 0 &&
                (c.w > maxWidth || c.h > maxHeight)) {
                continue;
            }
            const std::string path = dir + c.als;
            if (!fileExists(path)) continue;
            std::string text = readText(path);
            if (text.empty()) continue;

            AlsDoc candidateDoc;
            parseDoc(text, candidateDoc);
            std::string ballFile, alphaFile, sheetFile, fontFile, fontAlphaFile, titleFile;
            resolveFiles(candidateDoc, c.set, ballFile, alphaFile, sheetFile,
                         fontFile, fontAlphaFile, titleFile);
            if (!haveRequiredFiles(ballFile, alphaFile, sheetFile, fontFile, fontAlphaFile)) {
                continue;
            }
            sizeSet = c.set;
            doc = std::move(candidateDoc);
            als = std::move(text);
            break;
        }
    }
    if (sizeSet == 0 || als.empty()) return false;

    destroySetVisuals();

    layout_ = AlsLayout{};
    layout_.sizeSet = sizeSet;
    layout_.prefix = "set" + std::to_string(sizeSet) + "_";
    const std::string& p = layout_.prefix;
    auto get = [&](const std::string& key, int fallback) {
        return getInt(doc.strings, p + key, fallback);
    };

    if (sizeSet == 3) {
        layout_.backgroundW = 1273;
        layout_.backgroundH = 890;
        layout_.cell = 80;
        layout_.boardX = 333;
        layout_.boardY = 116;
        layout_.previewX = 1165;
        layout_.previewY = 195;
        layout_.previewGap = 10;
        layout_.scoreX = 162;
        layout_.scoreY = 310;
        layout_.scoreCaptionX = 78;
        layout_.scoreCaptionY = 198;
        layout_.timeX = 161;
        layout_.timeY = 480;
        layout_.timeCaptionX = 28;
        layout_.timeCaptionY = 367;
        layout_.timeBewellX = 25;
        layout_.timeBewellY = 430;
        layout_.previewCaptionX = 1107;
        layout_.previewCaptionY = 35;
        layout_.titleX = 8;
        layout_.titleY = 10;
        layout_.soundButtonX = 42;
        layout_.soundButtonY = 758;
        layout_.musicButtonX = 162;
        layout_.musicButtonY = 758;
        layout_.ballSfx1OffsetX = -7;
        layout_.ballSfx1OffsetY = -7;
        layout_.hintOfferX = 952;
        layout_.hintOfferY = 60;
        layout_.particleSteps = 10;
        layout_.cloudStartScale = 0.89f;
        layout_.cloudEndScale = 0.60f;
        layout_.particleFile = "bluestar_set3_particle.tga";
    } else if (sizeSet == 2) {
        layout_.backgroundW = 913;
        layout_.backgroundH = 638;
        layout_.cell = 57;
        layout_.boardX = 242;
        layout_.boardY = 85;
        layout_.previewX = 838;
        layout_.previewY = 140;
        layout_.previewGap = 7;
        layout_.scoreX = 111;
        layout_.scoreY = 222;
        layout_.scoreCaptionX = 54;
        layout_.scoreCaptionY = 145;
        layout_.timeX = 111;
        layout_.timeY = 342;
        layout_.timeCaptionX = 20;
        layout_.timeCaptionY = 265;
        layout_.timeBewellX = 15;
        layout_.timeBewellY = 306;
        layout_.previewCaptionX = 790;
        layout_.previewCaptionY = 28;
        layout_.titleX = 5;
        layout_.titleY = 7;
        layout_.soundButtonX = 50;
        layout_.soundButtonY = 555;
        layout_.musicButtonX = 135;
        layout_.musicButtonY = 555;
        layout_.ballSfx1OffsetX = -4;
        layout_.ballSfx1OffsetY = -4;
        layout_.hintOfferX = 667;
        layout_.hintOfferY = 42;
        layout_.particleSteps = 5;
        layout_.cloudStartScale = 0.60f;
        layout_.cloudEndScale = 0.40f;
        layout_.particleFile = "bluestar_set3_particle.tga";
    }

    layout_.backgroundW = get("background_sizex", layout_.backgroundW);
    layout_.backgroundH = get("background_sizey", layout_.backgroundH);
    layout_.cell = get("size", layout_.cell);
    layout_.boardX = get("boardx", layout_.boardX);
    layout_.boardY = get("boardy", layout_.boardY);
    layout_.previewX = get("previewx", layout_.previewX);
    layout_.previewY = get("previewy", layout_.previewY);
    layout_.previewGap = get("previewgap", layout_.previewGap);
    layout_.maxPreview = getInt(doc.strings, "max_preview_size", layout_.maxPreview);

    layout_.scoreX = get("scorex", layout_.scoreX);
    layout_.scoreY = get("scorey", layout_.scoreY);
    layout_.scoreCaptionX = get("scorecaption0x", layout_.scoreCaptionX);
    layout_.scoreCaptionY = get("scorecaption0y", layout_.scoreCaptionY);
    layout_.scoreCaption2000X = get("scorecaption2000x", layout_.scoreCaptionX);
    layout_.scoreCaption2000Y = get("scorecaption2000y", layout_.scoreCaptionY);

    layout_.timeX = get("timex", layout_.timeX);
    layout_.timeY = get("timey", layout_.timeY);
    layout_.timeCaptionX = get("timecaption0x", layout_.timeCaptionX);
    layout_.timeCaptionY = get("timecaption0y", layout_.timeCaptionY);
    layout_.timeCaption2000X = get("timecaption2000x", layout_.timeCaptionX);
    layout_.timeCaption2000Y = get("timecaption2000y", layout_.timeCaptionY);
    layout_.timeBewellX = get("timebewellx", layout_.timeBewellX);
    layout_.timeBewellY = get("timebewelly", layout_.timeBewellY);
    layout_.timeBewellScale = (sizeSet == 1) ? 0.454f : (sizeSet == 2 ? 0.717f : 1.0f);
    if (auto it = doc.transformedScales.find(toLower(p + "timebewell.jpg"));
        it != doc.transformedScales.end() && it->second > 0) {
        layout_.timeBewellScale = float(it->second) / 1000.0f;
    }

    layout_.previewCaptionX = get("previewcaption0x", layout_.previewCaptionX);
    layout_.previewCaptionY = get("previewcaption0y", layout_.previewCaptionY);
    layout_.previewCaption2000X = get("previewcaption2000x", layout_.previewCaptionX);
    layout_.previewCaption2000Y = get("previewcaption2000y", layout_.previewCaptionY);

    layout_.undoCaptionX = get("undocaption0x", layout_.undoCaptionX);
    layout_.undoCaptionY = get("undocaption0y", layout_.undoCaptionY);
    layout_.undoCaption2000X = get("undocaption2000x", layout_.undoCaptionX);
    layout_.undoCaption2000Y = get("undocaption2000y", layout_.undoCaptionY);
    layout_.undoBewellX = get("undobewellx", layout_.undoBewellX);
    layout_.undoBewellY = get("undobewelly", layout_.undoBewellY);
    // These keys are legacy: 1.81 has no undocaption/undobewell bitmap and the
    // executable contains no matching string or reference.  They are kept for
    // data fidelity but are not drawn as a HUD.

    layout_.titleX = get("title0x", layout_.titleX);
    layout_.titleY = get("title0y", layout_.titleY);
    layout_.title2000X = get("title2000x", layout_.titleX);
    layout_.title2000Y = get("title2000y", layout_.titleY);

    layout_.soundButtonX = get("soundbuttonx", layout_.soundButtonX);
    layout_.soundButtonY = get("soundbuttony", layout_.soundButtonY);
    layout_.musicButtonX = get("musicbuttonx", layout_.musicButtonX);
    layout_.musicButtonY = get("musicbuttony", layout_.musicButtonY);

    layout_.ballSfx1OffsetX = get("ballsfx1offsetx", layout_.ballSfx1OffsetX);
    layout_.ballSfx1OffsetY = get("ballsfx1offsety", layout_.ballSfx1OffsetY);
    layout_.hintOfferX = get("hintofferx", layout_.hintOfferX);
    layout_.hintOfferY = get("hintoffery", layout_.hintOfferY);
    if (auto it = doc.strings.find("selection_glow_pos"); it != doc.strings.end()) {
        layout_.selectionGlowBelow = toLower(it->second) != "above";
    }
    if (auto it = doc.strings.find("selection_playmode"); it != doc.strings.end()) {
        layout_.selectionPingPong = toLower(it->second) != "forward";
    }

    std::string glowFile = "bluestar_set" + std::to_string(sizeSet) + "_glowstill.tga";
    if (auto it = doc.anims.find(p + "glow.jpg"); it != doc.anims.end()) {
        const AnimInfo& a = it->second;
        if (!a.source.empty()) glowFile = a.source;
        if (a.steps > 0) layout_.glowSteps = a.steps;
        if (a.hasStartScale) layout_.glowStartScale = float(a.startScale) / 1000.0f;
        if (a.hasEndScale) layout_.glowEndScale = float(a.endScale) / 1000.0f;
    }
    if (auto it = doc.anims.find(p + "particleanim"); it != doc.anims.end()) {
        const AnimInfo& a = it->second;
        if (!a.source.empty()) layout_.particleFile = a.source;
        if (a.steps > 0) layout_.particleSteps = a.steps;
    }
    std::string cloudFile = "bluestar_cloud.tga";
    if (auto it = doc.anims.find("cloud_plopping_up.jpg"); it != doc.anims.end()) {
        const AnimInfo& a = it->second;
        if (!a.source.empty()) cloudFile = a.source;
        if (a.hasStartScale) layout_.cloudStartScale = float(a.startScale) / 1000.0f;
        if (a.hasEndScale) layout_.cloudEndScale = float(a.endScale) / 1000.0f;
    }

    // Register every sprite from the .als collections under a normalized name.
    for (const DibItem& d : doc.dibs) {
        Sprite s;
        s.src = d.src;
        s.logicalW = d.src.w;
        s.logicalH = d.src.h;
        s.valid = true;
        s.sheet = d.sheet;
        layout_.sprites[d.name] = s;
    }
    layout_.fontChars = doc.fontChars;
    layout_.sheetScaleX = 1.0f;
    layout_.sheetScaleY = 1.0f;
    layout_.fontScaleX = 1.0f;
    layout_.fontScaleY = 1.0f;

    // Alpha masks indexed by their normalized .als name.
    std::map<std::string, SDL_FRect> alphaRects;
    for (const DibItem& d : doc.alphas) alphaRects[d.name] = d.src;

    std::string ballFile, alphaFile, sheetFile, fontFile, fontAlphaFile, titleFile;
    resolveFiles(doc, sizeSet, ballFile, alphaFile, sheetFile, fontFile,
                 fontAlphaFile, titleFile);

    Image ball, alpha;
    const bool haveBall = loadImage(resDir + ballFile, ball);
    const bool haveAlpha = loadImage(resDir + alphaFile, alpha);
    if (!haveBall) {
        destroySetVisuals();
        return false;
    }

    const int baseBallW = (sizeSet == 1) ? 216 : (sizeSet == 2 ? 342 : 480);
    const int baseBallH = (sizeSet == 1) ? 252 : (sizeSet == 2 ? 399 : 560);
    const int baseAlphaW = (sizeSet == 1) ? 324 : (sizeSet == 2 ? 513 : 720);
    const int baseAlphaH = (sizeSet == 1) ? 72 : (sizeSet == 2 ? 114 : 160);
    const float ballScaleX = float(ball.w) / float(baseBallW);
    const float ballScaleY = float(ball.h) / float(baseBallH);
    const float alphaScaleX = haveAlpha ? (float(alpha.w) / float(baseAlphaW)) : 1.0f;
    const float alphaScaleY = haveAlpha ? (float(alpha.h) / float(baseAlphaH)) : 1.0f;

    for (auto& kv : layout_.sprites) {
        if (kv.second.sheet != SpriteSheet::Balls) continue;
        kv.second.src.x = std::round(kv.second.src.x * ballScaleX);
        kv.second.src.y = std::round(kv.second.src.y * ballScaleY);
        kv.second.src.w = std::round(kv.second.src.w * ballScaleX);
        kv.second.src.h = std::round(kv.second.src.h * ballScaleY);
    }

    Image ballOut;
    ballOut.w = ball.w;
    ballOut.h = ball.h;
    ballOut.px.assign(size_t(ballOut.w) * ballOut.h * 4, 0);
    for (const DibItem& d : doc.dibs) {
        if (d.sheet != SpriteSheet::Balls) continue;
        const int sx = int(std::lround(d.src.x * ballScaleX));
        const int sy = int(std::lround(d.src.y * ballScaleY));
        const int sw = int(std::lround(d.src.w * ballScaleX));
        const int sh = int(std::lround(d.src.h * ballScaleY));
        if (sx < 0 || sy < 0 || sw <= 0 || sh <= 0) continue;
        if (sx + sw > ball.w || sy + sh > ball.h) continue;

        SDL_FRect ar{0, 0, 0, 0};
        bool hasAlpha = false;
        if (!d.alpha.empty()) {
            auto it = alphaRects.find(d.alpha);
            if (it != alphaRects.end()) { ar = it->second; hasAlpha = true; }
        }

        const float axBase = ar.x * alphaScaleX;
        const float ayBase = ar.y * alphaScaleY;
        const float awScaled = ar.w * alphaScaleX;
        const float ahScaled = ar.h * alphaScaleY;
        for (int y = 0; y < sh; ++y) {
            for (int x = 0; x < sw; ++x) {
                const uint8_t* src = ball.px.data() + (size_t(sy + y) * ball.w + (sx + x)) * 4;
                uint8_t a = 255;
                if (hasAlpha && haveAlpha) {
                    const int ax = int(axBase + (float(x) + 0.5f) * awScaled / float(sw));
                    const int ay = int(ayBase + (float(y) + 0.5f) * ahScaled / float(sh));
                    if (ax >= 0 && ay >= 0 && ax < alpha.w && ay < alpha.h) {
                        const uint8_t* ap = alpha.px.data() + (size_t(ay) * alpha.w + ax) * 4;
                        a = ap[0];
                    } else {
                        a = 0;
                    }
                }
                uint8_t* dst = ballOut.px.data() + (size_t(sy + y) * ballOut.w + (sx + x)) * 4;
                dst[0] = src[0];
                dst[1] = src[1];
                dst[2] = src[2];
                dst[3] = a;
            }
        }
    }
    const SDL_ScaleMode ballFilter =
        (ballScaleX > 1.15f || ballScaleY > 1.15f) ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST;
    balls_.tex = makeTexture(renderer, ballOut.px.data(), ballOut.w, ballOut.h, ballFilter);
    balls_.w = ballOut.w;
    balls_.h = ballOut.h;

    // Full-resolution layout sheet, used for the HUD captions and buttons.
    Image sheet;
    if (!loadImage(resDir + sheetFile, sheet)) {
        destroySetVisuals();
        return false;
    }
    const float sheetScaleX = float(sheet.w) / 1273.0f;
    const float sheetScaleY = float(sheet.h) / 890.0f;
    layout_.sheetScaleX = sheetScaleX;
    layout_.sheetScaleY = sheetScaleY;
    for (auto& kv : layout_.sprites) {
        if (kv.second.sheet != SpriteSheet::Background) continue;
        kv.second.src.x = std::round(kv.second.src.x * sheetScaleX);
        kv.second.src.y = std::round(kv.second.src.y * sheetScaleY);
        kv.second.src.w = std::round(kv.second.src.w * sheetScaleX);
        kv.second.src.h = std::round(kv.second.src.h * sheetScaleY);
    }
    const SDL_ScaleMode sheetFilter =
        layout_.isHdPack() ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST;
    sheet_.tex = makeTexture(renderer, sheet.px.data(), sheet.w, sheet.h, sheetFilter);
    sheet_.w = sheet.w;
    sheet_.h = sheet.h;

    auto sampleCorner = [&](int refX, int refY) -> SDL_Color {
        const int px = std::clamp(int(std::lround(float(refX) * sheetScaleX)), 0, std::max(0, sheet.w - 1));
        const int py = std::clamp(int(std::lround(float(refY) * sheetScaleY)), 0, std::max(0, sheet.h - 1));
        const size_t idx = (size_t(py) * size_t(sheet.w) + size_t(px)) * 4;
        if (idx + 3 >= sheet.px.size()) return SDL_Color{108, 138, 174, 255};
        return SDL_Color{sheet.px[idx], sheet.px[idx + 1], sheet.px[idx + 2], 255};
    };
    layout_.bgTL = sampleCorner(20, 20);
    layout_.bgTR = sampleCorner(1253, 20);
    layout_.bgBL = sampleCorner(20, 870);
    layout_.bgBR = sampleCorner(1253, 870);

    // Background scaled once to the selected size (keeping asset pack resolution).
    // On Android we always compose Backdrop dynamically, saving an extra ~18 MB texture.
#ifndef __ANDROID__
    const int targetBgW = std::max(1, int(std::lround(float(layout_.backgroundW) * sheetScaleX)));
    const int targetBgH = std::max(1, int(std::lround(float(layout_.backgroundH) * sheetScaleY)));
    Image bg = sheet;
    if (bg.w != targetBgW || bg.h != targetBgH) {
        bg = resizeBilinear(sheet, targetBgW, targetBgH);
    }
    background_.tex = makeTexture(renderer, bg.px.data(), bg.w, bg.h, SDL_SCALEMODE_LINEAR);
    background_.w = bg.w;
    background_.h = bg.h;
#endif

    // Title atlas.
    Image title;
    if (loadImage(resDir + titleFile, title)) {
        const float titleScaleX = float(title.w) / 542.0f;
        const float titleScaleY = float(title.h) / 342.0f;
        for (auto& kv : layout_.sprites) {
            if (kv.second.sheet != SpriteSheet::Title) continue;
            kv.second.src.x = std::round(kv.second.src.x * titleScaleX);
            kv.second.src.y = std::round(kv.second.src.y * titleScaleY);
            kv.second.src.w = std::round(kv.second.src.w * titleScaleX);
            kv.second.src.h = std::round(kv.second.src.h * titleScaleY);
        }
        const SDL_ScaleMode titleFilter =
            (titleScaleX > 1.15f || titleScaleY > 1.15f) ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST;
        title_.tex = makeTexture(renderer, title.px.data(), title.w, title.h, titleFilter);
        title_.w = title.w;
        title_.h = title.h;
    }

    // Additive sparkle used by the normal-ball dissolve animation.
    Image glitz;
    const std::string glitzFile = "bluestar_set" + std::to_string(sizeSet) + "_glitzern2.tga";
    if (loadImage(resDir + glitzFile, glitz)) {
        glitzern_.tex = makeTexture(renderer, glitz.px.data(), glitz.w, glitz.h,
                                    SDL_SCALEMODE_LINEAR);
        glitzern_.w = glitz.w;
        glitzern_.h = glitz.h;
        if (glitzern_.tex) SDL_SetTextureBlendMode(glitzern_.tex, SDL_BLENDMODE_ADD);
    }

    // Font atlas + alpha.
    Image font, fontAlpha;
    if (loadImage(resDir + fontFile, font)) {
        const float fontScaleX = float(font.w) / 421.0f;
        const float fontScaleY = float(font.h) / 107.0f;
        layout_.fontScaleX = fontScaleX;
        layout_.fontScaleY = fontScaleY;
        for (auto& kv : layout_.fontChars) {
            kv.second.x = std::round(kv.second.x * fontScaleX);
            kv.second.y = std::round(kv.second.y * fontScaleY);
            kv.second.w = std::round(kv.second.w * fontScaleX);
            kv.second.h = std::round(kv.second.h * fontScaleY);
        }
        const bool haveFontAlpha = loadImage(resDir + fontAlphaFile, fontAlpha);
        const float faScaleX = haveFontAlpha ? (float(fontAlpha.w) / float(font.w)) : 1.0f;
        const float faScaleY = haveFontAlpha ? (float(fontAlpha.h) / float(font.h)) : 1.0f;
        Image fontOut;
        fontOut.w = font.w;
        fontOut.h = font.h;
        fontOut.px.assign(size_t(fontOut.w) * fontOut.h * 4, 0);
        for (int y = 0; y < font.h; ++y) {
            for (int x = 0; x < font.w; ++x) {
                const uint8_t* src = font.px.data() + (size_t(y) * font.w + x) * 4;
                uint8_t a = 255;
                if (haveFontAlpha) {
                    const int fax = std::clamp(int((float(x) + 0.5f) * faScaleX), 0, fontAlpha.w - 1);
                    const int fay = std::clamp(int((float(y) + 0.5f) * faScaleY), 0, fontAlpha.h - 1);
                    const uint8_t* ap = fontAlpha.px.data() + (size_t(fay) * fontAlpha.w + fax) * 4;
                    a = ap[0];
                }
                uint8_t* dst = fontOut.px.data() + (size_t(y) * fontOut.w + x) * 4;
                dst[0] = src[0];
                dst[1] = src[1];
                dst[2] = src[2];
                dst[3] = a;
            }
        }
        const SDL_ScaleMode fontFilter =
            (fontScaleX > 1.15f || fontScaleY > 1.15f) ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST;
        font_.tex = makeTexture(renderer, fontOut.px.data(), fontOut.w, fontOut.h, fontFilter);
        font_.w = fontOut.w;
        font_.h = fontOut.h;
    }

    // Optional selection glow, particle glint, and hint cloud FX art.
    {
        const std::string fallbackGlow = "bluestar_set" + std::to_string(sizeSet) + "_glowstill.tga";
        glow_ = loadTextureFile(renderer, resDir + glowFile, SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_ADD);
        if (!glow_.tex && glowFile != fallbackGlow) {
            glow_ = loadTextureFile(renderer, resDir + fallbackGlow, SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_ADD);
        }
    }
    {
        const std::string fallbackParticle =
            sizeSet == 1 ? "bluestar_set1_particle.tga" : "bluestar_set3_particle.tga";
        particle_ = loadTextureFile(renderer, resDir + layout_.particleFile,
                                    SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_ADD);
        if (!particle_.tex && layout_.particleFile != fallbackParticle) {
            particle_ = loadTextureFile(renderer, resDir + fallbackParticle,
                                        SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_ADD);
        }
    }
    {
        const std::string fallbackCloud = "bluestar_cloud.tga";
        Image cloud;
        std::string loadedCloudName = cloudFile;
        bool haveCloud = loadImage(resDir + cloudFile, cloud);
        if (!haveCloud && cloudFile != fallbackCloud) {
            loadedCloudName = fallbackCloud;
            haveCloud = loadImage(resDir + fallbackCloud, cloud);
        }
        if (haveCloud) {
            std::string cloudAlphaFile = "bluestar_cloud_a.tga";
            if (auto it = doc.jpgAlphas.find(loadedCloudName); it != doc.jpgAlphas.end()) {
                cloudAlphaFile = it->second;
            }
            Image cloudAlpha;
            if (loadImage(resDir + cloudAlphaFile, cloudAlpha) &&
                cloud.w > 0 && cloud.h > 0 && cloudAlpha.w > 0 && cloudAlpha.h > 0) {
                for (int y = 0; y < cloud.h; ++y) {
                    const int ay = (cloudAlpha.h == cloud.h)
                                       ? y
                                       : int(float(y) * float(cloudAlpha.h) / float(cloud.h));
                    for (int x = 0; x < cloud.w; ++x) {
                        const int ax = (cloudAlpha.w == cloud.w)
                                           ? x
                                           : int(float(x) * float(cloudAlpha.w) / float(cloud.w));
                        const uint8_t a = cloudAlpha.px[(size_t(ay) * cloudAlpha.w + ax) * 4];
                        cloud.px[(size_t(y) * cloud.w + x) * 4 + 3] = a;
                    }
                }
            }
            cloud_.tex = makeTexture(renderer, cloud.px.data(), cloud.w, cloud.h,
                                     SDL_SCALEMODE_LINEAR);
            if (cloud_.tex) {
                cloud_.w = cloud.w;
                cloud_.h = cloud.h;
                SDL_SetTextureBlendMode(cloud_.tex, SDL_BLENDMODE_BLEND);
            }
        }
    }

#ifdef __ANDROID__
    return sheet_.tex && balls_.tex;
#else
    return background_.tex && balls_.tex;
#endif
}

void Assets::loadSharedAux(SDL_Renderer* renderer, const std::string& dir) {
    const std::string resDir = dir + "/resources/";

    // Optional hint illustrations in <dataDir>/hints/.
    {
        namespace fs = std::filesystem;
        const fs::path hintsDir = fs::path(dir) / "hints";
        std::error_code ec;
        if (fs::exists(hintsDir, ec) && fs::is_directory(hintsDir, ec)) {
            for (const auto& entry : fs::directory_iterator(hintsDir, ec)) {
                if (ec) break;
                if (!entry.is_regular_file(ec)) continue;
                const std::string ext = toLower(entry.path().extension().string());
                if (ext != ".bmp" && ext != ".jpg" && ext != ".jpeg" &&
                    ext != ".png" && ext != ".tga") {
                    continue;
                }
                const std::string stem = toLower(entry.path().stem().string());
                if (stem.empty()) continue;
                int w = 0, h = 0, comp = 0;
                stbi_uc* data = stbi_load(entry.path().string().c_str(), &w, &h, &comp, 4);
                if (!data) continue;
                SDL_Texture* tex = makeTexture(renderer, data, w, h, SDL_SCALEMODE_LINEAR);
                stbi_image_free(data);
                if (!tex) continue;
                if (auto old = hintImages_.find(stem); old != hintImages_.end() && old->second.tex) {
                    SDL_DestroyTexture(old->second.tex);
                }
                hintImages_[stem] = Texture{tex, w, h};
            }
        }
    }

    // Optional tutorial pages and personal-best art.
    for (size_t i = 0; i < tutorialPages_.size(); ++i) {
        const std::string path = resDir + "tutorial_page" + std::to_string(i + 1) + ".jpg";
        tutorialPages_[i] = loadTextureFile(renderer, path, SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_BLEND);
    }
    for (size_t i = 0; i < personalArt_.size(); ++i) {
        const std::string path = resDir + "personal_" + std::to_string(i) + ".jpg";
        personalArt_[i] = loadTextureFile(renderer, path, SDL_SCALEMODE_LINEAR, SDL_BLENDMODE_BLEND);
    }

    // Sounds
    for (const char* name : {"plop", "plop_away", "explode", "combo", "fan", "hourglass", "splash", "error", "timeout"}) {
        SoundData s;
        if (loadOgg(dir + "/sound/" + name + ".ogg", s)) sounds_[name] = std::move(s);
    }

    // Music
    musicData_ = readBytes(dir + "/sound/Cosmic.XM");
}

bool Assets::loadOriginal(SDL_Renderer* renderer, const std::string& dir,
                          int maxWidth, int maxHeight, int preferredSet) {
    if (!loadSetVisuals(renderer, dir, maxWidth, maxHeight, preferredSet)) {
        return false;
    }

    const std::string resDir = dir + "/resources/";

    // Original TMainForm splash art (400x240 in the 1.81 assets).
    Image splash;
    if (loadImage(resDir + "splashscreen0.jpg", splash)) {
        splash_.tex = makeTexture(renderer, splash.px.data(), splash.w, splash.h);
        if (splash_.tex) SDL_SetTextureScaleMode(splash_.tex, SDL_SCALEMODE_LINEAR);
        splash_.w = splash.w;
        splash_.h = splash.h;
    }

    Image gameOver;
    if (loadImage(resDir + "gameover.jpg", gameOver)) {
        gameOver_.tex = makeTexture(renderer, gameOver.px.data(), gameOver.w, gameOver.h,
                                    SDL_SCALEMODE_LINEAR);
        gameOver_.w = gameOver.w;
        gameOver_.h = gameOver.h;
    }

    loadSharedAux(renderer, dir);

#ifdef __ANDROID__
    return sheet_.tex && balls_.tex;
#else
    return background_.tex && balls_.tex;
#endif
}

void Assets::makePlaceholder(SDL_Renderer* renderer) {
    layout_ = AlsLayout{};

    // Background: deep blue gradient with a subtle board area.
    Image bg;
    bg.w = layout_.backgroundW;
    bg.h = layout_.backgroundH;
    bg.px.assign(size_t(bg.w) * bg.h * 4, 0);
    for (int y = 0; y < bg.h; ++y) {
        const float t = float(y) / float(bg.h);
        for (int x = 0; x < bg.w; ++x) {
            const float u = float(x) / float(bg.w);
            uint8_t r = uint8_t(18 + 25 * u + 10 * t);
            uint8_t g = uint8_t(24 + 30 * u + 12 * t);
            uint8_t b = uint8_t(40 + 45 * u + 18 * t);
            setPixel(bg.px, bg.w, bg.h, x, y, r, g, b, 255);
        }
    }
    for (int y = layout_.boardY; y < layout_.boardY + layout_.cell * 9; ++y)
        for (int x = layout_.boardX; x < layout_.boardX + layout_.cell * 9; ++x)
            setPixel(bg.px, bg.w, bg.h, x, y, 30, 34, 44, 255);
    background_.tex = makeTexture(renderer, bg.px.data(), bg.w, bg.h, SDL_SCALEMODE_LINEAR);
    background_.w = bg.w;
    background_.h = bg.h;
    // No caption sheet in placeholder mode; keep sheet_ empty so destroy()
    // never frees the background texture twice.

    // Ball atlas in the original 6x7 layout.
    Image atlas;
    atlas.w = 216;
    atlas.h = 252;
    atlas.px.assign(size_t(atlas.w) * atlas.h * 4, 0);

    const uint8_t palette[9][3] = {
        {235, 210, 60}, {240, 240, 235}, {80, 190, 90}, {220, 60, 60},
        {180, 80, 200}, {240, 150, 40}, {70, 170, 230}, {60, 60, 70}, {60, 100, 240}
    };
    static const char* regularNames[9] = {
        "yellow", "white", "green", "red", "purple",
        "orange", "lblue", "black", "blue"
    };
    const int regularCells[9][2] = {
        {0,0},{1,0},{5,0},{0,1},{1,1},{2,1},{3,1},{5,1},{5,2}
    };
    for (int i = 0; i < 9; ++i) {
        const int col = regularCells[i][0], row = regularCells[i][1];
        fillCircle(atlas.px, atlas.w, atlas.h, col * 36 + 18, row * 36 + 18, 16,
                   palette[i][0], palette[i][1], palette[i][2]);
        addSprite(layout_, regularNames[i], col * 36, row * 36, 36, 36);
    }

    // Two-color placeholders: split circles matching (color, color2) pairs:
    // (1:blue/3:white), (2:red/6:orange), (5:green/4:yellow) in palette order:
    // 0:yellow, 1:white, 2:green, 3:red, 4:purple, 5:orange, 6:lblue, 7:black, 8:blue
    const int twoCells[3][2] = {{2,0},{3,0},{4,0}};
    static const char* twoNames[3] = {"twocolorredorange", "twocolorgreenyellow", "twocolorbluewhite"};
    static const int twoPaletteIdx[3][2] = {{3, 5}, {2, 0}, {8, 1}};
    for (int i = 0; i < 3; ++i) {
        const int col = twoCells[i][0], row = twoCells[i][1];
        const int cBot = twoPaletteIdx[i][1];
        const int cTop = twoPaletteIdx[i][0];
        fillCircle(atlas.px, atlas.w, atlas.h, col * 36 + 18, row * 36 + 18, 16,
                   palette[cBot][0], palette[cBot][1], palette[cBot][2]);
        for (int y = 0; y < 18; ++y)
            for (int x = 0; x < 36; ++x)
                if ((x - 18) * (x - 18) + (y - 18) * (y - 18) <= 256)
                    setPixel(atlas.px, atlas.w, atlas.h, col * 36 + x, row * 36 + y,
                             palette[cTop][0], palette[cTop][1], palette[cTop][2], 255);
        addSprite(layout_, twoNames[i], col * 36, row * 36, 36, 36);
    }

    auto simpleSpecial = [&](const char* name, int col, int row, uint8_t r, uint8_t g, uint8_t b) {
        fillCircle(atlas.px, atlas.w, atlas.h, col * 36 + 18, row * 36 + 18, 15, r, g, b);
        addSprite(layout_, name, col * 36, row * 36, 36, 36);
    };
    simpleSpecial("joker", 4, 1, 255, 120, 200);
    simpleSpecial("dynamite", 3, 2, 230, 60, 50);
    simpleSpecial("eimer", 4, 2, 160, 160, 170);
    simpleSpecial("3x", 0, 2, 250, 220, 80);
    simpleSpecial("6x", 1, 2, 250, 180, 60);
    simpleSpecial("9x", 2, 2, 250, 130, 40);
    simpleSpecial("hourglass", 3, 5, 240, 230, 180);
    simpleSpecial("magnet", 3, 6, 200, 60, 60);
    for (int i = 0; i < 5; ++i) {
        const int cells[5][2] = {{4,5},{5,5},{0,6},{1,6},{2,6}};
        simpleSpecial(("propeller" + std::to_string(i)).c_str(), cells[i][0], cells[i][1], 200, 210, 230);
    }
    for (int i = 0; i < 14; ++i) {
        const int col = (i + 1) % 6;
        const int row = 3 + (i + 1) / 6;
        const int cx = col * 36 + 18;
        const int cy = row * 36 + 18;
        const float u = float(i) / 13.0f;
        const float rad = 5.0f + u * 12.0f;
        const float fade = 1.0f - u * 0.72f;
        const uint8_t cr = uint8_t(255.0f - u * 35.0f);
        const uint8_t cg = uint8_t(std::clamp(235.0f - u * 170.0f, 0.0f, 255.0f));
        const uint8_t cb = uint8_t(std::clamp(130.0f - u * 115.0f, 0.0f, 255.0f));
        for (int y = cy - 17; y <= cy + 17; ++y) {
            for (int x = cx - 17; x <= cx + 17; ++x) {
                const float d = std::hypot(float(x - cx), float(y - cy));
                if (d <= rad) {
                    const float edge = std::clamp(1.0f - std::max(0.0f, d - rad * 0.65f) / std::max(1.0f, rad * 0.35f), 0.0f, 1.0f);
                    setPixel(atlas.px, atlas.w, atlas.h, x, y, cr, cg, cb,
                             uint8_t(std::clamp(edge * fade, 0.0f, 1.0f) * 255.0f));
                }
            }
        }
        addSprite(layout_, "explosion" + std::to_string(i), col * 36, row * 36, 36, 36);
    }

    balls_.tex = makeTexture(renderer, atlas.px.data(), atlas.w, atlas.h);
    balls_.w = atlas.w;
    balls_.h = atlas.h;

    // Procedural additive glowing ring for ball selection.
    {
        constexpr int S = 42;
        Image glow;
        glow.w = S;
        glow.h = S;
        glow.px.assign(size_t(S) * S * 4, 0);
        const float c = float(S - 1) * 0.5f;
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const float dx = float(x) - c;
                const float dy = float(y) - c;
                const float r = std::sqrt(dx * dx + dy * dy);
                const float dr = (r - 13.5f) / 3.8f;
                float intensity = std::exp(-dr * dr);
                if (r > 20.5f) intensity = 0.0f;
                const uint8_t cr = uint8_t(std::clamp(intensity * 40.0f, 0.0f, 255.0f));
                const uint8_t cg = uint8_t(std::clamp(intensity * 110.0f, 0.0f, 255.0f));
                const uint8_t cb = uint8_t(std::clamp(intensity * 235.0f, 0.0f, 255.0f));
                setPixel(glow.px, S, S, x, y, cr, cg, cb, 255);
            }
        }
        glow_.tex = makeTexture(renderer, glow.px.data(), S, S, SDL_SCALEMODE_LINEAR);
        if (glow_.tex) {
            glow_.w = S;
            glow_.h = S;
            SDL_SetTextureBlendMode(glow_.tex, SDL_BLENDMODE_ADD);
        }
    }

    // Procedural additive 4-point star glint for idle ball particles.
    {
        constexpr int S = 11;
        Image part;
        part.w = S;
        part.h = S;
        part.px.assign(size_t(S) * S * 4, 0);
        const float c = float(S - 1) * 0.5f;
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const float ax = std::abs(float(x) - c) / c;
                const float ay = std::abs(float(y) - c) / c;
                const float rayH = std::max(0.0f, 1.0f - ax) * std::exp(-ay * ay * 12.0f);
                const float rayV = std::max(0.0f, 1.0f - ay) * std::exp(-ax * ax * 12.0f);
                const float core = std::exp(-(ax * ax + ay * ay) * 6.0f);
                float intensity = std::clamp(0.75f * (rayH + rayV) + 0.55f * core, 0.0f, 1.0f);
                if (intensity < 0.02f) intensity = 0.0f;
                const uint8_t cr = uint8_t(std::clamp(intensity * 215.0f, 0.0f, 255.0f));
                const uint8_t cg = uint8_t(std::clamp(intensity * 205.0f, 0.0f, 255.0f));
                const uint8_t cb = uint8_t(std::clamp(intensity * 255.0f, 0.0f, 255.0f));
                setPixel(part.px, S, S, x, y, cr, cg, cb, 255);
            }
        }
        particle_.tex = makeTexture(renderer, part.px.data(), S, S, SDL_SCALEMODE_LINEAR);
        if (particle_.tex) {
            particle_.w = S;
            particle_.h = S;
            SDL_SetTextureBlendMode(particle_.tex, SDL_BLENDMODE_ADD);
        }
    }

    // Procedural soft rounded thought bubble for hint offers.
    {
        constexpr int W = 132;
        constexpr int H = 94;
        Image cld;
        cld.w = W;
        cld.h = H;
        cld.px.assign(size_t(W) * H * 4, 0);
        struct Circle { float cx, cy, r; };
        static const Circle lobes[] = {
            {44.0f, 44.0f, 25.0f},
            {68.0f, 34.0f, 28.0f},
            {92.0f, 44.0f, 24.0f},
            {52.0f, 54.0f, 21.0f},
            {82.0f, 54.0f, 21.0f},
            {34.0f, 77.0f, 7.0f},
            {21.0f, 86.0f, 4.0f},
        };
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                float d = 1e6f;
                for (const Circle& c : lobes) {
                    const float dx = float(x) - c.cx;
                    const float dy = float(y) - c.cy;
                    d = std::min(d, std::sqrt(dx * dx + dy * dy) - c.r);
                }
                const float alphaF = std::clamp(0.75f - d, 0.0f, 1.0f);
                const float border = std::clamp((d + 2.2f) / 2.2f, 0.0f, 1.0f);
                const uint8_t r = uint8_t(246.0f * (1.0f - border) + 145.0f * border);
                const uint8_t g = uint8_t(250.0f * (1.0f - border) + 170.0f * border);
                const uint8_t b = uint8_t(255.0f * (1.0f - border) + 205.0f * border);
                const uint8_t a = uint8_t(alphaF * 255.0f);
                setPixel(cld.px, W, H, x, y, r, g, b, a);
            }
        }
        cloud_.tex = makeTexture(renderer, cld.px.data(), W, H, SDL_SCALEMODE_LINEAR);
        if (cloud_.tex) {
            cloud_.w = W;
            cloud_.h = H;
            SDL_SetTextureBlendMode(cloud_.tex, SDL_BLENDMODE_BLEND);
        }
    }
}
