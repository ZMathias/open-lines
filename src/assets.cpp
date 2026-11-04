#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "assets.h"

#include <vorbis/vorbisfile.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>

namespace {

struct Image {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> px;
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
        size_t comma = s.find(',', pos);
        const std::string part = s.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
        try { v[i] = std::stoi(part); } catch (...) { v[i] = 0; }
        if (comma == std::string::npos) break;
        pos = comma + 1;
    }
    r.x = float(v[0]);
    r.y = float(v[1]);
    r.w = float(v[2] - v[0]);
    r.h = float(v[3] - v[1]);
    return r;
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

SDL_Texture* makeTexture(SDL_Renderer* r, const uint8_t* px, int w, int h) {
    if (!r || !px || w <= 0 || h <= 0) return nullptr;
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t) return nullptr;
    SDL_UpdateTexture(t, nullptr, px, w * 4);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    return t;
}

void setPixel(std::vector<uint8_t>& px, int w, int h, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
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

std::string stripExt(std::string s) {
    const size_t p = s.rfind('.');
    if (p != std::string::npos) s.resize(p);
    return s;
}

void addSprite(AlsLayout& l, const std::string& name, int x, int y, int w, int h) {
    Sprite s;
    s.src = SDL_FRect{float(x), float(y), float(w), float(h)};
    s.valid = true;
    l.sprites[stripExt(name)] = s;
}

} // namespace

Assets::~Assets() {
    destroy();
}

void Assets::destroy() {
    if (background_.tex) SDL_DestroyTexture(background_.tex);
    if (balls_.tex) SDL_DestroyTexture(balls_.tex);
    if (font_.tex) SDL_DestroyTexture(font_.tex);
    if (title_.tex) SDL_DestroyTexture(title_.tex);
    background_ = {};
    balls_ = {};
    font_ = {};
    title_ = {};
}

Sprite Assets::sprite(const std::string& name) const {
    auto it = layout_.sprites.find(stripExt(name));
    if (it != layout_.sprites.end()) return it->second;
    return {};
}

const SoundData* Assets::sound(const std::string& name) const {
    auto it = sounds_.find(name);
    return it == sounds_.end() ? nullptr : &it->second;
}

bool Assets::load(SDL_Renderer* renderer, const std::string& dataDir, std::string* error) {
    renderer_ = renderer;
    dataDir_ = dataDir;
    originalArt_ = loadOriginal(renderer, dataDir);
    if (!originalArt_) {
        makePlaceholder(renderer);
        if (error) *error = "Original assets not found; using placeholder art.";
    } else if (error) {
        *error = "";
    }
    return true;
}

bool Assets::loadOriginal(SDL_Renderer* renderer, const std::string& dir) {
    const std::string alsPath = dir + "/resources/Blue Star_Set1.als";
    if (!fileExists(alsPath)) return false;

    const std::string als = readText(alsPath);
    if (als.empty()) return false;

    // stringmap values
    size_t pos = 0;
    while ((pos = als.find("<string ", pos)) != std::string::npos) {
        const size_t end = als.find('>', pos);
        if (end == std::string::npos) break;
        const std::string tag = als.substr(pos, end - pos + 1);
        const std::string key = attr(tag, "key");
        const std::string value = attr(tag, "value");
        if (!key.empty() && !value.empty()) {
            try {
                if (key == "set1_background_sizex") layout_.backgroundW = std::stoi(value);
                else if (key == "set1_background_sizey") layout_.backgroundH = std::stoi(value);
                else if (key == "set1_size") layout_.cell = std::stoi(value);
                else if (key == "set1_boardx") layout_.boardX = std::stoi(value);
                else if (key == "set1_boardy") layout_.boardY = std::stoi(value);
                else if (key == "set1_previewx") layout_.previewX = std::stoi(value);
                else if (key == "set1_previewy") layout_.previewY = std::stoi(value);
                else if (key == "set1_previewgap") layout_.previewGap = std::stoi(value);
                else if (key == "max_preview_size") layout_.maxPreview = std::stoi(value);
                else if (key == "set1_scorex") layout_.scoreX = std::stoi(value);
                else if (key == "set1_scorey") layout_.scoreY = std::stoi(value);
                else if (key == "set1_scorecaption0x") layout_.scoreCaptionX = std::stoi(value);
                else if (key == "set1_scorecaption0y") layout_.scoreCaptionY = std::stoi(value);
                else if (key == "set1_timex") layout_.timeX = std::stoi(value);
                else if (key == "set1_timey") layout_.timeY = std::stoi(value);
                else if (key == "set1_timecaption0x") layout_.timeCaptionX = std::stoi(value);
                else if (key == "set1_timecaption0y") layout_.timeCaptionY = std::stoi(value);
                else if (key == "set1_previewcaption0x") layout_.previewCaptionX = std::stoi(value);
                else if (key == "set1_previewcaption0y") layout_.previewCaptionY = std::stoi(value);
                else if (key == "set1_soundbuttonx") layout_.soundButtonX = std::stoi(value);
                else if (key == "set1_soundbuttony") layout_.soundButtonY = std::stoi(value);
                else if (key == "set1_musicbuttonx") layout_.musicButtonX = std::stoi(value);
                else if (key == "set1_musicbuttony") layout_.musicButtonY = std::stoi(value);
            } catch (...) {}
        }
        pos = end + 1;
    }

    // Sprite collections
    pos = 0;
    while ((pos = als.find("<dibcollectionitem", pos)) != std::string::npos) {
        const size_t end = als.find('>', pos);
        if (end == std::string::npos) break;
        const std::string tag = als.substr(pos, end - pos + 1);
        const std::string name = attr(tag, "name");
        const std::string coords = attr(tag, "coords");
        if (!name.empty() && !coords.empty()) {
            const SDL_FRect r = parseCoords(coords);
            Sprite s; s.src = r; s.valid = true;
            layout_.sprites[stripExt(name)] = s;
        }
        pos = end + 1;
    }

    // Font characters
    pos = 0;
    while ((pos = als.find("<fontchar", pos)) != std::string::npos) {
        const size_t end = als.find('>', pos);
        if (end == std::string::npos) break;
        const std::string tag = als.substr(pos, end - pos + 1);
        std::string name = attr(tag, "name");
        const std::string coords = attr(tag, "coords");
        if (!name.empty() && !coords.empty()) {
            char c = name[0];
            if (c == '_') c = ' ';
            layout_.fontChars[c] = parseCoords(coords);
        }
        pos = end + 1;
    }

    // Background
    Image bg;
    if (loadImage(dir + "/resources/bluestar_set3_background.tga", bg)) {
        background_.tex = makeTexture(renderer, bg.px.data(), bg.w, bg.h);
        background_.w = bg.w;
        background_.h = bg.h;
    }

    // Ball atlas with alpha masks
    Image ball, alpha;
    const bool haveBall = loadImage(dir + "/resources/bluestar_set1_balls.tga", ball);
    const bool haveAlpha = loadImage(dir + "/resources/bluestar_set1_alphas.tga", alpha);
    if (haveBall) {
        Image out;
        out.w = ball.w;
        out.h = ball.h;
        out.px.assign(size_t(out.w) * out.h * 4, 0);

        const int cell = 36;
        auto maskCell = [](int col, int row) -> std::pair<int, int> {
            // (column, row) in the 324x72 alpha atlas. -1 means no mask.
            if (row == 0 || row == 1) return {6, 0}; // ball mask
            if (row == 2) {
                if (col == 0) return {0, 0}; // 3x
                if (col == 1) return {1, 0}; // 6x
                if (col == 2) return {2, 0}; // 9x
                if (col == 3) return {4, 0}; // dynamite
                if (col == 4) return {3, 0}; // bucket
                return {6, 0};               // blue ball
            }
            if (row == 5) {
                if (col == 3) return {5, 0}; // hourglass
                if (col == 4) return {0, 1}; // propeller0
                if (col == 5) return {1, 1}; // propeller1
                return {-1, -1};             // explosions
            }
            if (row == 6) {
                if (col == 0) return {7, 0}; // propeller2
                if (col == 1) return {8, 0}; // propeller3
                if (col == 2) return {2, 1}; // propeller4
                if (col == 3) return {3, 1}; // magnet
                return {-1, -1};
            }
            return {-1, -1}; // empty / explosions
        };

        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 6; ++col) {
                const auto [mc, mr] = maskCell(col, row);
                const bool keepOpaque = (row == 3 && col == 0); // empty cell sprite
                const int bx = col * cell, by = row * cell;
                // Background color for color-keyed cells.
                uint8_t bgR = 0, bgG = 0, bgB = 0;
                if (mc < 0 && !keepOpaque) {
                    const uint8_t* p = ball.px.data() + (size_t(by) * ball.w + bx) * 4;
                    bgR = p[0]; bgG = p[1]; bgB = p[2];
                }
                for (int y = 0; y < cell; ++y) {
                    for (int x = 0; x < cell; ++x) {
                        const int sx = bx + x, sy = by + y;
                        const uint8_t* src = ball.px.data() + (size_t(sy) * ball.w + sx) * 4;
                        uint8_t a = 255;
                        if (keepOpaque) {
                            a = 255;
                        } else if (mc >= 0 && haveAlpha) {
                            const int ax = mc * cell + x;
                            const int ay = mr * cell + y;
                            if (ax < alpha.w && ay < alpha.h) {
                                const uint8_t* ap = alpha.px.data() + (size_t(ay) * alpha.w + ax) * 4;
                                a = ap[0];
                            }
                        } else {
                            const int dr = int(src[0]) - int(bgR);
                            const int dg = int(src[1]) - int(bgG);
                            const int db = int(src[2]) - int(bgB);
                            if (dr * dr + dg * dg + db * db < 100) a = 0;
                        }
                        uint8_t* dst = out.px.data() + (size_t(sy) * out.w + sx) * 4;
                        dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2]; dst[3] = a;
                    }
                }
            }
        }
        balls_.tex = makeTexture(renderer, out.px.data(), out.w, out.h);
        balls_.w = out.w;
        balls_.h = out.h;
    }

    // Title lettering
    Image title;
    if (loadImage(dir + "/resources/bluestar_schriftzug.tga", title)) {
        title_.tex = makeTexture(renderer, title.px.data(), title.w, title.h);
        title_.w = title.w;
        title_.h = title.h;
    }

    // Font atlas + alpha
    Image font, fontAlpha;
    const bool haveFont = loadImage(dir + "/resources/bluestar_fonts.tga", font);
    const bool haveFontAlpha = loadImage(dir + "/resources/bluestar_set3_A_fonts.tga", fontAlpha);
    if (haveFont) {
        Image out;
        out.w = font.w;
        out.h = font.h;
        out.px.assign(size_t(out.w) * out.h * 4, 0);
        for (int y = 0; y < font.h; ++y) {
            for (int x = 0; x < font.w; ++x) {
                const uint8_t* src = font.px.data() + (size_t(y) * font.w + x) * 4;
                uint8_t a = 255;
                if (haveFontAlpha && x < fontAlpha.w && y < fontAlpha.h) {
                    const uint8_t* ap = fontAlpha.px.data() + (size_t(y) * fontAlpha.w + x) * 4;
                    a = ap[0];
                }
                uint8_t* dst = out.px.data() + (size_t(y) * out.w + x) * 4;
                dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2]; dst[3] = a;
            }
        }
        font_.tex = makeTexture(renderer, out.px.data(), out.w, out.h);
        font_.w = out.w;
        font_.h = out.h;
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
    background_.tex = makeTexture(renderer, bg.px.data(), bg.w, bg.h);
    background_.w = bg.w;
    background_.h = bg.h;

    // Ball atlas in the original 6x7 layout.
    Image atlas;
    atlas.w = 216;
    atlas.h = 252;
    atlas.px.assign(size_t(atlas.w) * atlas.h * 4, 0);

    const uint8_t palette[9][3] = {
        {235, 210, 60}, {240, 240, 235}, {80, 190, 90}, {220, 60, 60},
        {180, 80, 200}, {240, 150, 40}, {70, 170, 230}, {60, 60, 70}, {60, 100, 240}
    };
    const char* regularNames[9] = {
        "set1_yellow", "set1_white", "set1_green", "set1_red", "set1_purple",
        "set1_orange", "set1_lblue", "set1_black", "set1_blue"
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
    const char* twoNames[3] = {"set1_twocolorredorange", "set1_twocolorgreenyellow", "set1_twocolorbluewhite"};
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
    simpleSpecial("set1_joker", 4, 1, 255, 120, 200);
    simpleSpecial("set1_dynamite", 3, 2, 230, 60, 50);
    simpleSpecial("set1_eimer", 4, 2, 160, 160, 170);
    simpleSpecial("set1_3x", 0, 2, 250, 220, 80);
    simpleSpecial("set1_6x", 1, 2, 250, 180, 60);
    simpleSpecial("set1_9x", 2, 2, 250, 130, 40);
    simpleSpecial("set1_hourglass", 3, 5, 240, 230, 180);
    simpleSpecial("set1_magnet", 3, 6, 200, 60, 60);
    for (int i = 0; i < 5; ++i) {
        const int cells[5][2] = {{4,5},{5,5},{0,6},{1,6},{2,6}};
        simpleSpecial(("set1_propeller" + std::to_string(i)).c_str(), cells[i][0], cells[i][1], 200, 210, 230);
    }
    for (int i = 0; i < 14; ++i) {
        const int col = (i + 1) % 6;
        const int row = 3 + (i + 1) / 6;
        addSprite(layout_, "set1_explosion" + std::to_string(i), col * 36, row * 36, 36, 36);
    }
    addSprite(layout_, "set1_empty", 0, 3, 36, 36);

    balls_.tex = makeTexture(renderer, atlas.px.data(), atlas.w, atlas.h);
    balls_.w = atlas.w;
    balls_.h = atlas.h;
}
