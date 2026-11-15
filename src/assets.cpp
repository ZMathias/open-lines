#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "assets.h"

#include <vorbis/vorbisfile.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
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

struct AlsDoc {
    std::map<std::string, std::string> strings;
    std::vector<DibItem> dibs;
    std::vector<DibItem> alphas;
    std::map<char, SDL_FRect> fontChars;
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

std::string attr(const std::string& tag, const std::string& name) {
    const std::string key = name + "=";
    size_t p = tag.find(key);
    if (p == std::string::npos) return {};
    p += key.size();
    while (p < tag.size() && std::isspace(static_cast<unsigned char>(tag[p]))) ++p;
    if (p >= tag.size()) return {};
    const char quote = tag[p];
    if (quote != '"' && quote != '\'') return {};
    ++p;
    const size_t e = tag.find(quote, p);
    if (e == std::string::npos) return {};
    return tag.substr(p, e - p);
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

Assets::~Assets() {
    destroy();
}

void Assets::destroy() {
    if (background_.tex) SDL_DestroyTexture(background_.tex);
    if (sheet_.tex) SDL_DestroyTexture(sheet_.tex);
    if (balls_.tex) SDL_DestroyTexture(balls_.tex);
    if (font_.tex) SDL_DestroyTexture(font_.tex);
    if (title_.tex) SDL_DestroyTexture(title_.tex);
    if (glitzern_.tex) SDL_DestroyTexture(glitzern_.tex);
    if (splash_.tex) SDL_DestroyTexture(splash_.tex);
    if (gameOver_.tex) SDL_DestroyTexture(gameOver_.tex);
    background_ = {};
    sheet_ = {};
    balls_ = {};
    font_ = {};
    title_ = {};
    glitzern_ = {};
    splash_ = {};
    gameOver_ = {};
    sounds_.clear();
    musicData_.clear();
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

bool Assets::load(SDL_Renderer* renderer, const std::string& dataDir, std::string* error,
                  int maxWidth, int maxHeight, int preferredSet) {
    // Reloading a different graphics size must not leak the old textures or
    // leave stale SoundData pointers in the audio mixer.
    destroy();
    renderer_ = renderer;
    dataDir_ = dataDir;
    originalArt_ = loadOriginal(renderer, dataDir, maxWidth, maxHeight, preferredSet);
    if (!originalArt_) {
        makePlaceholder(renderer);
        if (error) *error = "Original assets not found; using placeholder art.";
    } else if (error) {
        *error = "";
    }
    return true;
}

bool Assets::loadOriginal(SDL_Renderer* renderer, const std::string& dir,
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
        layout_.previewCaptionX = 1107;
        layout_.previewCaptionY = 35;
        layout_.titleX = 8;
        layout_.titleY = 10;
        layout_.soundButtonX = 42;
        layout_.soundButtonY = 758;
        layout_.musicButtonX = 162;
        layout_.musicButtonY = 758;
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
        layout_.previewCaptionX = 790;
        layout_.previewCaptionY = 28;
        layout_.titleX = 5;
        layout_.titleY = 7;
        layout_.soundButtonX = 50;
        layout_.soundButtonY = 555;
        layout_.musicButtonX = 135;
        layout_.musicButtonY = 555;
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

    // Register every sprite from the .als collections under a normalized name.
    for (const DibItem& d : doc.dibs) {
        Sprite s;
        s.src = d.src;
        s.valid = true;
        s.sheet = d.sheet;
        layout_.sprites[d.name] = s;
    }
    layout_.fontChars = doc.fontChars;

    // Alpha masks indexed by their normalized .als name.
    std::map<std::string, SDL_FRect> alphaRects;
    for (const DibItem& d : doc.alphas) alphaRects[d.name] = d.src;

    std::string ballFile, alphaFile, sheetFile, fontFile, fontAlphaFile, titleFile;
    resolveFiles(doc, sizeSet, ballFile, alphaFile, sheetFile, fontFile,
                 fontAlphaFile, titleFile);

    Image ball, alpha;
    const bool haveBall = loadImage(resDir + ballFile, ball);
    const bool haveAlpha = loadImage(resDir + alphaFile, alpha);
    if (!haveBall) return false;

    Image ballOut;
    ballOut.w = ball.w;
    ballOut.h = ball.h;
    ballOut.px.assign(size_t(ballOut.w) * ballOut.h * 4, 0);
    for (const DibItem& d : doc.dibs) {
        if (d.sheet != SpriteSheet::Balls) continue;
        const int sx = int(std::lround(d.src.x));
        const int sy = int(std::lround(d.src.y));
        const int sw = int(std::lround(d.src.w));
        const int sh = int(std::lround(d.src.h));
        if (sx < 0 || sy < 0 || sw <= 0 || sh <= 0) continue;
        if (sx + sw > ball.w || sy + sh > ball.h) continue;

        SDL_FRect ar{0, 0, 0, 0};
        bool hasAlpha = false;
        if (!d.alpha.empty()) {
            auto it = alphaRects.find(d.alpha);
            if (it != alphaRects.end()) { ar = it->second; hasAlpha = true; }
        }

        for (int y = 0; y < sh; ++y) {
            for (int x = 0; x < sw; ++x) {
                const uint8_t* src = ball.px.data() + (size_t(sy + y) * ball.w + (sx + x)) * 4;
                uint8_t a = 255;
                if (hasAlpha && haveAlpha) {
                    const int ax = int(ar.x) + int(float(x) * ar.w / float(sw));
                    const int ay = int(ar.y) + int(float(y) * ar.h / float(sh));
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
    balls_.tex = makeTexture(renderer, ballOut.px.data(), ballOut.w, ballOut.h);
    balls_.w = ballOut.w;
    balls_.h = ballOut.h;

    // Full-resolution layout sheet, used for the HUD captions and buttons.
    Image sheet;
    if (!loadImage(resDir + sheetFile, sheet)) return false;
    sheet_.tex = makeTexture(renderer, sheet.px.data(), sheet.w, sheet.h);
    sheet_.w = sheet.w;
    sheet_.h = sheet.h;

    // Background scaled once to the selected size.
    Image bg = sheet;
    if (bg.w != layout_.backgroundW || bg.h != layout_.backgroundH) {
        bg = resizeBilinear(sheet, layout_.backgroundW, layout_.backgroundH);
    }
    background_.tex = makeTexture(renderer, bg.px.data(), bg.w, bg.h, SDL_SCALEMODE_LINEAR);
    background_.w = bg.w;
    background_.h = bg.h;

    // Title atlas.
    Image title;
    if (loadImage(resDir + titleFile, title)) {
        title_.tex = makeTexture(renderer, title.px.data(), title.w, title.h);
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
        const bool haveFontAlpha = loadImage(resDir + fontAlphaFile, fontAlpha);
        Image fontOut;
        fontOut.w = font.w;
        fontOut.h = font.h;
        fontOut.px.assign(size_t(fontOut.w) * fontOut.h * 4, 0);
        for (int y = 0; y < font.h; ++y) {
            for (int x = 0; x < font.w; ++x) {
                const uint8_t* src = font.px.data() + (size_t(y) * font.w + x) * 4;
                uint8_t a = 255;
                if (haveFontAlpha && x < fontAlpha.w && y < fontAlpha.h) {
                    const uint8_t* ap = fontAlpha.px.data() + (size_t(y) * fontAlpha.w + x) * 4;
                    a = ap[0];
                }
                uint8_t* dst = fontOut.px.data() + (size_t(y) * fontOut.w + x) * 4;
                dst[0] = src[0];
                dst[1] = src[1];
                dst[2] = src[2];
                dst[3] = a;
            }
        }
        font_.tex = makeTexture(renderer, fontOut.px.data(), fontOut.w, fontOut.h);
        font_.w = fontOut.w;
        font_.h = fontOut.h;
    }

    // Original TMainForm splash art (400x240 in the 1.81 assets).
    Image splash;
    if (loadImage(resDir + "splashscreen0.jpg", splash)) {
        splash_.tex = makeTexture(renderer, splash.px.data(), splash.w, splash.h);
        // The splash is a rendered JPEG, not pixel art; smooth scaling keeps it
        // from looking blocky when the launcher fills a 4K window.
        if (splash_.tex) SDL_SetTextureScaleMode(splash_.tex, SDL_SCALEMODE_LINEAR);
        splash_.w = splash.w;
        splash_.h = splash.h;
    }

    // "Game Over!" banner extracted from TGAMEOVERFORM.Image1.Picture.  It is
    // a runtime JPEG rather than a file in resources/, so a missing copy only
    // disables the bitmap and leaves the text fallback in drawGameOver().
    Image gameOver;
    if (loadImage(resDir + "gameover.jpg", gameOver)) {
        gameOver_.tex = makeTexture(renderer, gameOver.px.data(), gameOver.w, gameOver.h,
                                    SDL_SCALEMODE_LINEAR);
        gameOver_.w = gameOver.w;
        gameOver_.h = gameOver.h;
    }

    // Sounds
    for (const char* name : {"plop", "plop_away", "explode", "combo", "fan", "hourglass", "splash", "error", "timeout"}) {
        SoundData s;
        if (loadOgg(dir + "/sound/" + name + ".ogg", s)) sounds_[name] = std::move(s);
    }

    // Music
    musicData_ = readBytes(dir + "/sound/Cosmic.XM");

    return background_.tex && balls_.tex;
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

    // Two-color placeholders: split circles.
    const int twoCells[3][2] = {{2,0},{3,0},{4,0}};
    static const char* twoNames[3] = {"twocolorredorange", "twocolorgreenyellow", "twocolorbluewhite"};
    for (int i = 0; i < 3; ++i) {
        const int col = twoCells[i][0], row = twoCells[i][1];
        fillCircle(atlas.px, atlas.w, atlas.h, col * 36 + 18, row * 36 + 18, 16,
                   palette[(i * 3 + 3) % 9][0], palette[(i * 3 + 3) % 9][1], palette[(i * 3 + 3) % 9][2]);
        for (int y = 0; y < 18; ++y)
            for (int x = 0; x < 36; ++x)
                if ((x - 18) * (x - 18) + (y - 18) * (y - 18) <= 256)
                    setPixel(atlas.px, atlas.w, atlas.h, col * 36 + x, row * 36 + y,
                             palette[(i * 3 + 6) % 9][0], palette[(i * 3 + 6) % 9][1], palette[(i * 3 + 6) % 9][2], 255);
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
        addSprite(layout_, "explosion" + std::to_string(i), col * 36, row * 36, 36, 36);
    }
    addSprite(layout_, "empty", 0, 3, 36, 36);

    balls_.tex = makeTexture(renderer, atlas.px.data(), atlas.w, atlas.h);
    balls_.w = atlas.w;
    balls_.h = atlas.h;
}
