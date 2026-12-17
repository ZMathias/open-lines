#include "persistence.h"
#include "platform.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>

namespace Persistence {
namespace {

std::string joinPath(const std::string& dir, const std::string& file) {
    if (dir.empty()) return {};
    if (dir.back() == '/' || dir.back() == '\\') return dir + file;
    return dir + "/" + file;
}

bool fileExists(const std::string& path) {
    if (path.empty()) return false;
    std::ifstream f(path, std::ios::binary);
    return f.good();
}

bool isValidDataDir(const std::string& dir) {
    if (dir.empty()) return false;
    for (int set = 1; set <= 3; ++set) {
        if (fileExists(joinPath(dir, "resources/Blue Star_Set" + std::to_string(set) + ".als"))) {
            return true;
        }
    }
    return false;
}

std::string stripNewlines(std::string s) {
    s.erase(std::remove_if(s.begin(), s.end(),
                           [](char c) { return c == '\r' || c == '\n'; }),
            s.end());
    return s;
}

std::string sanitizeField(std::string s) {
    s.erase(std::remove_if(s.begin(), s.end(),
                           [](char c) { return c == '\r' || c == '\n' || c == '\t'; }),
            s.end());
    return s;
}

void stripTrailingCR(std::string& s) {
    if (!s.empty() && s.back() == '\r') s.pop_back();
}

void ensureDirExists(const std::string& dir);

bool writeFileAtomically(const std::string& path, const std::string& content) {
    if (path.empty()) return false;
    const std::string tmpPath = path + ".tmp";
    {
        std::ofstream f(tmpPath, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f.write(content.data(), std::streamsize(content.size()));
        f.flush();
        if (!f) {
            f.close();
            std::remove(tmpPath.c_str());
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(tmpPath, path, ec);
    if (ec) {
        std::remove(tmpPath.c_str());
        std::ofstream direct(path, std::ios::binary | std::ios::trunc);
        if (!direct) return false;
        direct.write(content.data(), std::streamsize(content.size()));
        direct.flush();
        return bool(direct);
    }
    return true;
}

std::string exeBase() {
    return Platform::assetRoot();
}

std::string localDate(const char* format) {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char buf[32] = {0};
    std::strftime(buf, sizeof(buf), format, &tm);
    return buf;
}

void ensureDirExists(const std::string& dir) {
    if (dir.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
}

bool parseBool(const std::string& v, bool& out) {
    try {
        out = std::stoi(v) != 0;
        return true;
    } catch (...) {
        return false;
    }
}

bool parseInt(const std::string& v, int& out) {
    try {
        out = std::stoi(v);
        return true;
    } catch (...) {
        return false;
    }
}

bool parseUInt32(const std::string& v, uint32_t& out) {
    size_t i = 0;
    while (i < v.size() && std::isspace(static_cast<unsigned char>(v[i]))) ++i;
    if (i >= v.size() || v[i] == '-') return false;
    try {
        size_t idx = 0;
        const unsigned long parsed = std::stoul(v.substr(i), &idx, 10);
        if (idx == 0 || parsed > std::numeric_limits<uint32_t>::max()) return false;
        out = static_cast<uint32_t>(parsed);
        return true;
    } catch (...) {
        return false;
    }
}

bool parseFloat(const std::string& v, float& out) {
    try {
        const float parsed = std::stof(v);
        if (!std::isfinite(parsed)) return false;
        out = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

void clampSettings(UserSettings& s, int& selectedLevel) {
    selectedLevel = std::clamp(selectedLevel, 0, 7);
    s.preferredSet = std::clamp(s.preferredSet, 0, 3);
    if (!std::isfinite(s.musicVolume)) s.musicVolume = 0.40f;
    if (!std::isfinite(s.sfxVolume)) s.sfxVolume = 0.70f;
    s.musicVolume = std::clamp(s.musicVolume, 0.0f, 1.0f);
    s.sfxVolume = std::clamp(s.sfxVolume, 0.0f, 1.0f);
    s.assetPack = stripNewlines(std::move(s.assetPack));
    s.lastPlayerName = stripNewlines(std::move(s.lastPlayerName));
    s.custom.clamp();
}

void sortAndCapModeScores(std::vector<HighscoreEntry>& entries) {
    std::stable_sort(entries.begin(), entries.end(),
                     [](const HighscoreEntry& a, const HighscoreEntry& b) {
                         return a.score > b.score;
                     });
    if (entries.size() > 10) entries.resize(10);
}

} // namespace

std::string defaultPrefDir() {
    char* pref = SDL_GetPrefPath("ArcadeLines", "ArcadeLines");
    if (!pref) return {};
    std::string out(pref);
    SDL_free(pref);
    return out;
}

std::string findDataDir(const std::string& cliData) {
    if (isValidDataDir(cliData)) return cliData;

    if (const char* envDir = std::getenv("ARCADELINES_DATA_DIR")) {
        if (isValidDataDir(envDir)) return envDir;
    }
    if (const char* envLegacy = std::getenv("ARCADELINES_DATA")) {
        if (isValidDataDir(envLegacy)) return envLegacy;
    }

    const std::string base = exeBase();
    std::vector<std::string> candidates;
    for (const char* pack : {"original", "hd_2x", "hd_4x"}) {
        candidates.push_back(std::string("./assets/") + pack);
        candidates.push_back(std::string("../assets/") + pack);
        if (!base.empty()) {
            candidates.push_back(joinPath(base, std::string("assets/") + pack));
            candidates.push_back(joinPath(base, std::string("../assets/") + pack));
            candidates.push_back(joinPath(base, std::string("../share/arcade-lines/assets/") + pack));
        }
    }
    candidates.push_back("./resources/..");

    for (const std::string& c : candidates) {
        if (isValidDataDir(c)) {
            if (c == "./resources/.." && isValidDataDir(".")) return ".";
            return c;
        }
    }
    return {};
}

std::string friendlyPackLabel(const std::string& id) {
    if (id == "original") return "Original (1x)";
    if (id == "hd_2x") return "HD Crisp (2x)";
    if (id == "hd_4x") return "HD Crisp (4x)";
    std::string out = id;
    bool capNext = true;
    for (char& c : out) {
        if (c == '_' || c == '-') {
            c = ' ';
            capNext = true;
        } else if (capNext) {
            c = char(std::toupper(static_cast<unsigned char>(c)));
            capNext = false;
        }
    }
    return out.empty() ? std::string("Custom") : out;
}

int packSortRank(const std::string& id) {
    if (id == "original") return 0;
    if (id == "hd_2x") return 1;
    if (id == "hd_4x") return 2;
    return 10;
}

std::vector<AssetPackInfo> discoverAssetPacks(const std::string& currentDataDir) {
    namespace fs = std::filesystem;
    std::vector<fs::path> roots;
    auto addRoot = [&](const fs::path& p) {
        if (p.empty()) return;
        std::error_code ec;
        if (fs::is_directory(p, ec)) roots.push_back(p);
    };

    if (!currentDataDir.empty()) {
        std::error_code ec;
        const fs::path cur = fs::weakly_canonical(fs::path(currentDataDir), ec);
        if (!ec && !cur.parent_path().empty()) {
            addRoot(cur.parent_path());
        } else {
            addRoot(fs::path(currentDataDir).parent_path());
        }
    }

    addRoot("./assets");
    addRoot("../assets");
    const std::string base = exeBase();
    if (!base.empty()) {
        addRoot(fs::path(base) / "assets");
        addRoot(fs::path(base) / "../assets");
        addRoot(fs::path(base) / "../share/arcade-lines/assets");
    }

    std::vector<AssetPackInfo> packs;
    std::vector<std::string> seenCanon;
    auto tryAddPackDir = [&](const fs::path& dir, const std::string& fallbackId = {}) {
        const std::string dirStr = dir.lexically_normal().string();
        if (!isValidDataDir(dirStr)) return;
        std::error_code ec;
        const fs::path canon = fs::weakly_canonical(dir, ec);
        const std::string key = (!ec ? canon : dir.lexically_normal()).string();
        if (std::find(seenCanon.begin(), seenCanon.end(), key) != seenCanon.end()) return;
        seenCanon.push_back(key);

        std::string id = dir.filename().string();
        if (id.empty() || id == "." || id == "..") id = fallbackId;
        if (id.empty()) id = "custom";
        packs.push_back(AssetPackInfo{id, friendlyPackLabel(id), dirStr});
    };

    for (const fs::path& root : roots) {
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(root, ec)) {
            if (!entry.is_directory(ec)) continue;
            tryAddPackDir(entry.path());
        }
    }

    if (!currentDataDir.empty()) {
        tryAddPackDir(fs::path(currentDataDir), "original");
    }

    std::sort(packs.begin(), packs.end(), [](const AssetPackInfo& a, const AssetPackInfo& b) {
        const int ra = packSortRank(a.id);
        const int rb = packSortRank(b.id);
        if (ra != rb) return ra < rb;
        return a.id < b.id;
    });
    return packs;
}

std::string findFont(const std::string& dataDir) {
    const std::string base = exeBase();
    std::vector<std::string> candidates;

    if (!dataDir.empty()) {
        candidates.push_back(joinPath(dataDir, "../fonts/LiberationSans-Regular.ttf"));
        candidates.push_back(joinPath(dataDir, "../fonts/NotoSans-Regular.ttf"));
    }
    candidates.push_back("assets/fonts/LiberationSans-Regular.ttf");
    candidates.push_back("assets/fonts/NotoSans-Regular.ttf");

    if (!base.empty()) {
        candidates.push_back(joinPath(base, "assets/fonts/LiberationSans-Regular.ttf"));
        candidates.push_back(joinPath(base, "assets/fonts/NotoSans-Regular.ttf"));
        candidates.push_back(joinPath(base, "../assets/fonts/LiberationSans-Regular.ttf"));
        candidates.push_back(joinPath(base, "../assets/fonts/NotoSans-Regular.ttf"));
        candidates.push_back(joinPath(base, "../share/arcade-lines/fonts/LiberationSans-Regular.ttf"));
        candidates.push_back(joinPath(base, "../share/arcade-lines/fonts/NotoSans-Regular.ttf"));
    }

    const char* systemFonts[] = {
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf",
        "/usr/share/fonts/TTF/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/google-noto/NotoSans-Regular.ttf",
    };
    for (const char* p : systemFonts) candidates.emplace_back(p);

    for (const std::string& c : candidates) {
        if (fileExists(c)) return c;
    }
    return {};
}

std::string findBoldFont(const std::string& dataDir) {
    const std::string base = exeBase();
    std::vector<std::string> candidates;

    if (!dataDir.empty()) {
        candidates.push_back(joinPath(dataDir, "../fonts/LiberationSans-Bold.ttf"));
        candidates.push_back(joinPath(dataDir, "../fonts/NotoSans-Bold.ttf"));
    }
    candidates.push_back("assets/fonts/LiberationSans-Bold.ttf");
    candidates.push_back("assets/fonts/NotoSans-Bold.ttf");

    if (!base.empty()) {
        candidates.push_back(joinPath(base, "assets/fonts/LiberationSans-Bold.ttf"));
        candidates.push_back(joinPath(base, "assets/fonts/NotoSans-Bold.ttf"));
        candidates.push_back(joinPath(base, "../assets/fonts/LiberationSans-Bold.ttf"));
        candidates.push_back(joinPath(base, "../assets/fonts/NotoSans-Bold.ttf"));
        candidates.push_back(joinPath(base, "../share/arcade-lines/fonts/LiberationSans-Bold.ttf"));
        candidates.push_back(joinPath(base, "../share/arcade-lines/fonts/NotoSans-Bold.ttf"));
    }

    const char* systemFonts[] = {
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Bold.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Bold.ttf",
        "/usr/share/fonts/liberation-sans/LiberationSans-Bold.ttf",
        "/usr/share/fonts/TTF/LiberationSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/google-noto/NotoSans-Bold.ttf",
    };
    for (const char* p : systemFonts) candidates.emplace_back(p);

    for (const std::string& c : candidates) {
        if (fileExists(c)) return c;
    }
    return {};
}

std::string currentDate() { return localDate("%Y-%m-%d"); }
std::string currentMonth() { return localDate("%Y-%m"); }

std::string defaultPlayerName() {
    const char* raw = std::getenv("USER");
    if (!raw || !*raw) raw = std::getenv("USERNAME");
    std::string cleaned = raw ? stripNewlines(raw) : std::string();
    return cleaned.empty() ? std::string("Player") : cleaned;
}

bool loadSettings(const std::string& prefPath, UserSettings& out, int& selectedLevel) {
    if (prefPath.empty()) {
        clampSettings(out, selectedLevel);
        return false;
    }
    std::ifstream f(joinPath(prefPath, "settings.txt"));
    if (!f) {
        clampSettings(out, selectedLevel);
        return false;
    }

    bool seenEnableFlags = false;
    std::string line;
    while (std::getline(f, line)) {
        stripTrailingCR(line);
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr(0, eq);
        const std::string v = line.substr(eq + 1);

        if (k == "size" || k == "graphics_set") parseInt(v, out.preferredSet);
        else if (k == "level") parseInt(v, selectedLevel);
        else if (k == "autosave") parseBool(v, out.autosave);
        else if (k == "music_vol" || k == "music_volume") parseFloat(v, out.musicVolume);
        else if (k == "sfx_vol" || k == "sfx_volume") parseFloat(v, out.sfxVolume);
        else if (k == "music" || k == "music_on") parseBool(v, out.musicOn);
        else if (k == "sfx" || k == "sfx_on") parseBool(v, out.sfxOn);
        else if (k == "fullscreen") parseBool(v, out.fullscreen);
        else if (k == "colorblind") parseBool(v, out.colorblind);
        else if (k == "reduced_motion") parseBool(v, out.reducedMotion);
        else if (k == "show_hints") parseBool(v, out.showHints);
        else if (k == "path_preview") parseBool(v, out.pathPreview);
        else if (k == "procedural_graphics") parseBool(v, out.proceduralGraphics);
        else if (k == "asset_pack") out.assetPack = stripNewlines(v);
        else if (k == "last_player_name") out.lastPlayerName = stripNewlines(v);
        else if (k == "personal_letter_shown") parseBool(v, out.personalLetterShown);
        else if (k == "shown_hints_mask") parseUInt32(v, out.shownHintsMask);
        else if (k == "custom_start_balls") parseInt(v, out.custom.startBalls);
        else if (k == "custom_min_row_size") parseInt(v, out.custom.minimumRowSize);
        else if (k == "custom_new_balls") parseInt(v, out.custom.startNewBallsPerMove);
        else if (k == "custom_inc_moves") parseInt(v, out.custom.increaseNMoves);
        else if (k == "custom_colors") parseInt(v, out.custom.regularColors);
        else if (k == "custom_undo") parseInt(v, out.custom.startUndo);
        else if (k == "custom_time_limit") parseInt(v, out.custom.startTimeLeft);
        else if (k == "custom_twocolor") parseInt(v, out.custom.twoColorProb);
        else if (k == "custom_joker") parseInt(v, out.custom.jokerProb);
        else if (k == "custom_multi") parseInt(v, out.custom.multiplicatorProb);
        else if (k == "custom_bucket") parseInt(v, out.custom.bucketProb);
        else if (k == "custom_dynamite") parseInt(v, out.custom.dynamiteProb);
        else if (k == "custom_propeller") parseInt(v, out.custom.propellerProb);
        else if (k == "custom_hourglass") parseInt(v, out.custom.hourglassProb);
        else if (k == "custom_magnet") parseInt(v, out.custom.magnetProb);
        else if (k == "custom_en_twocolor") { parseBool(v, out.custom.enableTwoColor); seenEnableFlags = true; }
        else if (k == "custom_en_joker") { parseBool(v, out.custom.enableJoker); seenEnableFlags = true; }
        else if (k == "custom_en_multi") { parseBool(v, out.custom.enableMultiplicator); seenEnableFlags = true; }
        else if (k == "custom_en_bucket") { parseBool(v, out.custom.enableBucket); seenEnableFlags = true; }
        else if (k == "custom_en_dynamite") { parseBool(v, out.custom.enableDynamite); seenEnableFlags = true; }
        else if (k == "custom_en_propeller") { parseBool(v, out.custom.enablePropeller); seenEnableFlags = true; }
        else if (k == "custom_en_hourglass") { parseBool(v, out.custom.enableHourglass); seenEnableFlags = true; }
        else if (k == "custom_en_magnet") { parseBool(v, out.custom.enableMagnet); seenEnableFlags = true; }
    }
    if (!seenEnableFlags) {
        out.custom.enableTwoColor = out.custom.twoColorProb > 0;
        out.custom.enableJoker = out.custom.jokerProb > 0;
        out.custom.enableMultiplicator = out.custom.multiplicatorProb > 0;
        out.custom.enableBucket = out.custom.bucketProb > 0;
        out.custom.enableDynamite = out.custom.dynamiteProb > 0;
        out.custom.enablePropeller = out.custom.propellerProb > 0;
        out.custom.enableHourglass = out.custom.hourglassProb > 0;
        out.custom.enableMagnet = out.custom.magnetProb > 0;
    }

    clampSettings(out, selectedLevel);
    return true;
}

bool saveSettings(const std::string& prefPath, const UserSettings& settings, int selectedLevel) {
    if (prefPath.empty()) return false;
    ensureDirExists(prefPath);

    UserSettings clean = settings;
    clampSettings(clean, selectedLevel);

    std::ostringstream f;
    f << "size=" << clean.preferredSet << '\n';
    f << "level=" << selectedLevel << '\n';
    f << "autosave=" << (clean.autosave ? 1 : 0) << '\n';
    f << "music_vol=" << clean.musicVolume << '\n';
    f << "sfx_vol=" << clean.sfxVolume << '\n';
    f << "music=" << (clean.musicOn ? 1 : 0) << '\n';
    f << "sfx=" << (clean.sfxOn ? 1 : 0) << '\n';
    f << "fullscreen=" << (clean.fullscreen ? 1 : 0) << '\n';
    f << "colorblind=" << (clean.colorblind ? 1 : 0) << '\n';
    f << "reduced_motion=" << (clean.reducedMotion ? 1 : 0) << '\n';
    f << "show_hints=" << (clean.showHints ? 1 : 0) << '\n';
    f << "path_preview=" << (clean.pathPreview ? 1 : 0) << '\n';
    f << "procedural_graphics=" << (clean.proceduralGraphics ? 1 : 0) << '\n';
    f << "asset_pack=" << clean.assetPack << '\n';
    f << "last_player_name=" << clean.lastPlayerName << '\n';
    f << "personal_letter_shown=" << (clean.personalLetterShown ? 1 : 0) << '\n';
    f << "shown_hints_mask=" << clean.shownHintsMask << '\n';
    f << "custom_start_balls=" << clean.custom.startBalls << '\n';
    f << "custom_min_row_size=" << clean.custom.minimumRowSize << '\n';
    f << "custom_new_balls=" << clean.custom.startNewBallsPerMove << '\n';
    f << "custom_inc_moves=" << clean.custom.increaseNMoves << '\n';
    f << "custom_colors=" << clean.custom.regularColors << '\n';
    f << "custom_undo=" << clean.custom.startUndo << '\n';
    f << "custom_time_limit=" << clean.custom.startTimeLeft << '\n';
    f << "custom_twocolor=" << clean.custom.twoColorProb << '\n';
    f << "custom_joker=" << clean.custom.jokerProb << '\n';
    f << "custom_multi=" << clean.custom.multiplicatorProb << '\n';
    f << "custom_bucket=" << clean.custom.bucketProb << '\n';
    f << "custom_dynamite=" << clean.custom.dynamiteProb << '\n';
    f << "custom_propeller=" << clean.custom.propellerProb << '\n';
    f << "custom_hourglass=" << clean.custom.hourglassProb << '\n';
    f << "custom_magnet=" << clean.custom.magnetProb << '\n';
    f << "custom_en_twocolor=" << (clean.custom.enableTwoColor ? 1 : 0) << '\n';
    f << "custom_en_joker=" << (clean.custom.enableJoker ? 1 : 0) << '\n';
    f << "custom_en_multi=" << (clean.custom.enableMultiplicator ? 1 : 0) << '\n';
    f << "custom_en_bucket=" << (clean.custom.enableBucket ? 1 : 0) << '\n';
    f << "custom_en_dynamite=" << (clean.custom.enableDynamite ? 1 : 0) << '\n';
    f << "custom_en_propeller=" << (clean.custom.enablePropeller ? 1 : 0) << '\n';
    f << "custom_en_hourglass=" << (clean.custom.enableHourglass ? 1 : 0) << '\n';
    f << "custom_en_magnet=" << (clean.custom.enableMagnet ? 1 : 0) << '\n';

    return writeFileAtomically(joinPath(prefPath, "settings.txt"), f.str());
}

void loadHighscores(const std::string& prefPath, HighscoreMap& out) {
    out.clear();
    if (prefPath.empty()) return;
    std::ifstream f(joinPath(prefPath, "highscores.txt"));
    if (!f) return;

    std::string line;
    while (std::getline(f, line)) {
        stripTrailingCR(line);
        if (line.empty()) continue;

        HighscoreEntry entry;
        int mode = 0;
        if (line.find('\t') != std::string::npos) {
            std::istringstream ss(line);
            std::string modeText;
            std::string scoreText;
            if (!std::getline(ss, modeText, '\t') ||
                !std::getline(ss, scoreText, '\t')) {
                continue;
            }
            if (!parseInt(modeText, mode) || !parseInt(scoreText, entry.score)) {
                continue;
            }
            std::getline(ss, entry.name, '\t');
            std::getline(ss, entry.date);
        } else {
            std::istringstream ss(line);
            if (!(ss >> mode >> entry.score)) continue;
        }

        if (mode < 0 || mode > 7 || entry.score <= 0) continue;
        entry.name = sanitizeField(std::move(entry.name));
        entry.date = sanitizeField(std::move(entry.date));
        if (entry.name.empty()) entry.name = "Player";
        out[mode].push_back(std::move(entry));
    }

    for (auto& [mode, entries] : out) {
        (void)mode;
        sortAndCapModeScores(entries);
    }
}

void saveHighscores(const std::string& prefPath, const HighscoreMap& map) {
    if (prefPath.empty()) return;
    ensureDirExists(prefPath);
    std::ostringstream f;
    for (const auto& [mode, entries] : map) {
        if (mode < 0 || mode > 7) continue;
        for (const HighscoreEntry& e : entries) {
            std::string cleanName = sanitizeField(e.name);
            if (cleanName.empty()) cleanName = "Player";
            const std::string cleanDate = sanitizeField(e.date);
            f << mode << '\t' << e.score << '\t' << cleanName << '\t' << cleanDate << '\n';
        }
    }
    writeFileAtomically(joinPath(prefPath, "highscores.txt"), f.str());
}

bool qualifiesForTop10(const HighscoreMap& map, int mode, int score) {
    if (mode < 0 || mode > 7 || score <= 0) return false;
    auto it = map.find(mode);
    if (it == map.end() || it->second.size() < 10) return true;

    std::vector<HighscoreEntry> sorted = it->second;
    sortAndCapModeScores(sorted);
    // Original THighScoreManager (0x00500e64 / 0x00500f88): ties for 10th place qualify.
    return score >= sorted[9].score;
}

int insertHighscore(HighscoreMap& map, int mode, const std::string& name, int score, const std::string& date) {
    if (mode < 0 || mode > 7 || score <= 0) return -1;

    std::vector<HighscoreEntry>& entries = map[mode];
    sortAndCapModeScores(entries);
    if (entries.size() >= 10 && score < entries[9].score) {
        return -1;
    }

    HighscoreEntry entry;
    entry.score = score;
    entry.name = sanitizeField(name);
    if (entry.name.empty()) entry.name = "Player";
    entry.date = sanitizeField(date);

    auto pos = std::find_if(entries.begin(), entries.end(),
                            [score](const HighscoreEntry& e) { return e.score < score; });
    const int idx = static_cast<int>(std::distance(entries.begin(), pos));
    if (idx >= 10) return -1;

    entries.insert(pos, std::move(entry));
    if (entries.size() > 10) entries.resize(10);
    return idx;
}

void resetHighscores(const std::string& prefPath, HighscoreMap& map) {
    map.clear();
    saveHighscores(prefPath, map);
}

void loadStatistics(const std::string& prefPath, AllTimeStats& out) {
    out = AllTimeStats{};
    if (prefPath.empty()) return;

    std::ifstream f(joinPath(prefPath, "statistics.txt"));
    if (!f) return;

    std::string magic;
    int version = 0;
    if (!(f >> magic >> version) || magic != "ALSTATS" || version != 1) return;

    AllTimeStats tmp{};
    if (!(f >> tmp.games >> tmp.moves >> tmp.rows >> tmp.balls >> tmp.points >>
          tmp.longestRow >> tmp.bestCombo >> tmp.highestMove)) {
        return;
    }

    std::string label;
    while (f >> label) {
        if (label == "rowhist") {
            for (long long& v : tmp.rowLengthHist) {
                if (!(f >> v)) return;
            }
        } else if (label == "comboHist") {
            for (long long& v : tmp.comboHist) {
                if (!(f >> v)) return;
            }
        }
    }

    tmp.games = std::max<long long>(0, tmp.games);
    tmp.moves = std::max<long long>(0, tmp.moves);
    tmp.rows = std::max<long long>(0, tmp.rows);
    tmp.balls = std::max<long long>(0, tmp.balls);
    tmp.points = std::max<long long>(0, tmp.points);
    tmp.longestRow = std::max(0, tmp.longestRow);
    tmp.bestCombo = std::max(0, tmp.bestCombo);
    tmp.highestMove = std::max(0, tmp.highestMove);
    for (long long& v : tmp.rowLengthHist) v = std::max<long long>(0, v);
    for (long long& v : tmp.comboHist) v = std::max<long long>(0, v);
    out = tmp;
}

void saveStatistics(const std::string& prefPath, const AllTimeStats& stats) {
    if (prefPath.empty()) return;
    ensureDirExists(prefPath);

    std::ostringstream f;
    f << "ALSTATS 1\n";
    f << stats.games << ' ' << stats.moves << ' ' << stats.rows << ' '
      << stats.balls << ' ' << stats.points << ' '
      << stats.longestRow << ' ' << stats.bestCombo << ' '
      << stats.highestMove << '\n';
    f << "rowhist";
    for (long long v : stats.rowLengthHist) f << ' ' << v;
    f << "\ncomboHist";
    for (long long v : stats.comboHist) f << ' ' << v;
    f << '\n';
    writeFileAtomically(joinPath(prefPath, "statistics.txt"), f.str());
}

void recordAllTimeStatistics(AllTimeStats& stats, const Game& game) {
    const std::array<int, Game::N + 1>& rows = game.rowLengthHistogram();
    const std::array<int, 33>& combos = game.comboHistogram();

    stats.games += 1;
    stats.moves += game.moves();
    stats.rows += game.totalRows();
    stats.balls += game.totalBalls();
    stats.points += game.score();
    stats.longestRow = std::max(stats.longestRow, game.longestRow());
    stats.bestCombo = std::max(stats.bestCombo, game.bestCombo());
    stats.highestMove = std::max(stats.highestMove, game.highestMoveScore());
    for (size_t i = 0; i < stats.rowLengthHist.size(); ++i) {
        stats.rowLengthHist[i] += rows[i];
    }
    for (size_t i = 0; i < stats.comboHist.size(); ++i) {
        stats.comboHist[i] += combos[i];
    }
}

void resetAllTimeStatistics(const std::string& prefPath, AllTimeStats& stats) {
    stats = AllTimeStats{};
    saveStatistics(prefPath, stats);
}

std::string sessionPath(const std::string& prefPath) {
    return joinPath(prefPath, "session.txt");
}

void clearSession(const std::string& prefPath) {
    const std::string path = sessionPath(prefPath);
    if (!path.empty()) std::remove(path.c_str());
}

bool saveSession(const std::string& prefPath, const Game& game, int selectedLevel) {
    if (prefPath.empty()) return false;
    if (game.moveAnim().active || game.isBusy()) return false;
    if (game.moves() <= 0 || game.gameOver()) {
        clearSession(prefPath);
        return false;
    }

    ensureDirExists(prefPath);
    std::ostringstream f;
    f << "ARCADE_LINES_SAVE 3\n";
    f << selectedLevel << ' ' << game.level().handle << '\n';
    if (game.level().handle == 6) {
        const LevelData& lv = game.level();
        f << "custom " << lv.startBalls << ' ' << lv.minimumRowSize << ' '
          << lv.startNewBallsPerMove << ' ' << lv.increaseNMoves << ' '
          << lv.regularColors << ' ' << lv.startUndo << ' '
          << lv.twoColorProb << ' ' << lv.jokerProb << ' '
          << lv.multiplicatorProb << ' ' << lv.bucketProb << ' '
          << lv.dynamiteProb << ' ' << lv.propellerProb << ' '
          << lv.hourglassProb << ' ' << lv.magnetProb << ' '
          << (lv.timeBased ? lv.startTimeLeft : 0) << '\n';
    }
    if (!game.saveState(f)) return false;

    if (!writeFileAtomically(sessionPath(prefPath), f.str())) {
        clearSession(prefPath);
        return false;
    }
    return true;
}

bool loadSession(const std::string& prefPath, Game& game, int& selectedLevel,
                 const std::vector<LevelData>& levels, const CustomLevelConfig& custom) {
    const std::string path = sessionPath(prefPath);
    if (path.empty() || levels.empty()) return false;

    std::ifstream f(path);
    if (!f) return false;

    std::string magic;
    int version = 0;
    if (!(f >> magic >> version)) {
        clearSession(prefPath);
        return false;
    }

    const bool isSaveMagic = (magic == "ARCADE_LINES_SAVE" && version >= 1 && version <= 3);
    const bool isLegacyAlport = (magic == "ALPORT" && version == 1);
    if (!isSaveMagic && !isLegacyAlport) {
        clearSession(prefPath);
        return false;
    }

    std::string rest;
    std::getline(f, rest);

    std::string nextLine;
    if (!std::getline(f, nextLine)) {
        clearSession(prefPath);
        return false;
    }
    stripTrailingCR(nextLine);

    int levelIndex = selectedLevel;
    int savedHandle = -1;
    std::istream* stateStream = &f;
    std::istringstream inlineStateStream;
    CustomLevelConfig savedCustom = custom;
    bool hasSavedCustom = false;

    if (nextLine.rfind("ALGAME", 0) == 0 && isSaveMagic && version == 1) {
        // Version 1 saves without a metadata line start immediately at ALGAME.
        std::ostringstream oss;
        oss << nextLine << '\n' << f.rdbuf();
        inlineStateStream.str(oss.str());
        stateStream = &inlineStateStream;
    } else {
        std::istringstream ls(nextLine);
        std::string firstTok;
        if (!(ls >> firstTok)) {
            clearSession(prefPath);
            return false;
        }
        if (firstTok == "level") {
            if (!(ls >> levelIndex)) {
                clearSession(prefPath);
                return false;
            }
        } else if (!parseInt(firstTok, levelIndex)) {
            clearSession(prefPath);
            return false;
        }

        int secondInt = -1;
        if (ls >> secondInt) {
            if (isSaveMagic && version >= 2) {
                savedHandle = secondInt;
            }
        }

        if (isSaveMagic && version >= 3) {
            std::string line3;
            if (std::getline(f, line3)) {
                stripTrailingCR(line3);
                if (line3.rfind("custom ", 0) == 0) {
                    std::istringstream cs(line3.substr(7));
                    CustomLevelConfig parsedCustom{};
                    if (cs >> parsedCustom.startBalls >> parsedCustom.minimumRowSize >>
                        parsedCustom.startNewBallsPerMove >> parsedCustom.increaseNMoves >>
                        parsedCustom.regularColors >> parsedCustom.startUndo >>
                        parsedCustom.twoColorProb >> parsedCustom.jokerProb >>
                        parsedCustom.multiplicatorProb >> parsedCustom.bucketProb >>
                        parsedCustom.dynamiteProb >> parsedCustom.propellerProb) {
                        if (!(cs >> parsedCustom.hourglassProb >> parsedCustom.magnetProb >>
                              parsedCustom.startTimeLeft)) {
                            parsedCustom.hourglassProb = 0;
                            parsedCustom.magnetProb = 0;
                            parsedCustom.startTimeLeft = 0;
                        }
                        parsedCustom.enableTwoColor = parsedCustom.twoColorProb > 0;
                        parsedCustom.enableJoker = parsedCustom.jokerProb > 0;
                        parsedCustom.enableMultiplicator = parsedCustom.multiplicatorProb > 0;
                        parsedCustom.enableBucket = parsedCustom.bucketProb > 0;
                        parsedCustom.enableDynamite = parsedCustom.dynamiteProb > 0;
                        parsedCustom.enablePropeller = parsedCustom.propellerProb > 0;
                        parsedCustom.enableHourglass = parsedCustom.hourglassProb > 0;
                        parsedCustom.enableMagnet = parsedCustom.magnetProb > 0;
                        parsedCustom.clamp();
                        savedCustom = parsedCustom;
                        hasSavedCustom = true;
                    }
                } else {
                    std::ostringstream oss;
                    oss << line3 << '\n' << f.rdbuf();
                    inlineStateStream.str(oss.str());
                    stateStream = &inlineStateStream;
                }
            }
        }
    }

    int resolvedIndex = -1;
    if (savedHandle >= 0) {
        for (int i = 0; i < int(levels.size()); ++i) {
            if (levels[i].handle == savedHandle) {
                resolvedIndex = i;
                break;
            }
        }
    } else if (levelIndex >= 0 && levelIndex < int(levels.size())) {
        resolvedIndex = levelIndex;
    }

    if (resolvedIndex < 0 || resolvedIndex >= int(levels.size())) {
        clearSession(prefPath);
        return false;
    }

    LevelData levelCfg = levels[resolvedIndex];
    if (levelCfg.handle == 6) {
        levelCfg = (hasSavedCustom ? savedCustom : custom).toLevelData(levelCfg);
    }

    game.start(levelCfg);
    if (!game.loadState(*stateStream) || game.gameOver() || game.moves() <= 0) {
        clearSession(prefPath);
        return false;
    }

    selectedLevel = resolvedIndex;
    return true;
}

} // namespace Persistence
