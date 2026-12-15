#include "level.h"
#include "blowfish.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace {

std::string readFile(const std::string& path) {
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
    std::ifstream f(path);
    return f.good();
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

int attrInt(const std::string& tag, const std::string& name, int fallback) {
    const std::string v = attr(tag, name);
    if (v.empty()) return fallback;
    try {
        return std::stoi(v);
    } catch (...) {
        return fallback;
    }
}

LevelData parseLevel(const std::string& xml, int fallbackHandle, const std::string& source) {
    LevelData d = LevelData{};
    d.handle = fallbackHandle;

    size_t p = xml.find("<FivepLevel");
    if (p == std::string::npos) return d;
    size_t e = xml.find('>', p);
    if (e == std::string::npos) return d;
    const std::string tag = xml.substr(p, e - p + 1);
    d.sourceFile = source;

    d.handle = attrInt(tag, "i_handle", fallbackHandle);
    d.timeBased = attrInt(tag, "i_istimebased", 0) != 0;
    d.startBalls = std::clamp(attrInt(tag, "i_startballs", d.startBalls), 0, 80);
    d.minimumRowSize = std::clamp(attrInt(tag, "i_minimumrowsize", d.minimumRowSize), 2, 9);
    d.regularColors = std::clamp(attrInt(tag, "i_regballcolors", d.regularColors), 1, 9);
    d.startNewBallsPerMove = std::clamp(attrInt(tag, "i_startnewballspermove", d.startNewBallsPerMove), 0, 9);
    d.currentNewBallsPerMove = std::clamp(attrInt(tag, "i_currentnewballspermove", d.startNewBallsPerMove), 0, 9);
    d.nextMoveNewBalls = std::clamp(attrInt(tag, "i_nextmovenewballs", d.currentNewBallsPerMove), 0, 9);
    d.startUndo = std::max(0, attrInt(tag, "i_startundo", d.startUndo));
    d.currentUndo = std::max(0, attrInt(tag, "i_currentundo", d.startUndo));
    d.startTimeLeft = std::max(0, attrInt(tag, "i_starttimeleft", 0));
    d.currentTimeLeft = std::max(0, attrInt(tag, "i_currenttimeleft", d.startTimeLeft));
    d.increaseNMoves = std::max(0, attrInt(tag, "i_increasenmoves", 0));
    d.stepsBallInc = std::max(0, attrInt(tag, "i_stepsballinc", 0));
    d.nextStepsBallInc = std::max(0, attrInt(tag, "i_nextstepsballinc", 0));
    d.startNextStepsToNextBallIncrease = std::max(0, attrInt(tag, "i_startnextstepstonextballincrease", 0));
    d.startStepsToNextBallIncrease = std::max(0, attrInt(tag, "i_startstepstonextballincrease", 0));
    d.jokerProb = std::clamp(attrInt(tag, "i_jokerprob", 0), 0, 100);
    d.twoColorProb = std::clamp(attrInt(tag, "i_twocolorprob", 0), 0, 100);
    d.bucketProb = std::clamp(attrInt(tag, "i_bucketprob", 0), 0, 100);
    d.dynamiteProb = std::clamp(attrInt(tag, "i_dynamiteprob", 0), 0, 100);
    d.multiplicatorProb = std::clamp(attrInt(tag, "i_multiplicatorprob", 0), 0, 100);
    d.propellerProb = std::clamp(attrInt(tag, "i_propellerprob", 0), 0, 100);
    d.hourglassProb = std::clamp(attrInt(tag, "i_hourglassprob", 0), 0, 100);
    d.magnetProb = std::clamp(attrInt(tag, "i_magnetprob", 0), 0, 100);

    d.name = modeName(d.handle);
    return d;
}

LevelData builtin(int handle) {
    LevelData d = LevelData{};
    d.handle = handle;
    d.name = modeName(handle);
    d.minimumRowSize = 5;
    d.startUndo = d.currentUndo = 5;

    switch (handle) {
    case 0: // Kids
        d.regularColors = 6; d.startBalls = 3;
        d.startNewBallsPerMove = d.currentNewBallsPerMove = d.nextMoveNewBalls = 2;
        d.jokerProb = 6; d.twoColorProb = 6; d.bucketProb = 3;
        break;
    case 1: // Easy
        d.regularColors = 7; d.startBalls = 5;
        d.startNewBallsPerMove = d.currentNewBallsPerMove = d.nextMoveNewBalls = 2;
        d.jokerProb = 4; d.twoColorProb = 6; d.bucketProb = 2; d.dynamiteProb = 6;
        d.multiplicatorProb = 3; d.propellerProb = 2;
        break;
    case 2: // Regular
        d.regularColors = 7; d.startBalls = 5;
        d.startNewBallsPerMove = d.currentNewBallsPerMove = d.nextMoveNewBalls = 2;
        d.jokerProb = 7; d.twoColorProb = 4; d.bucketProb = 2; d.dynamiteProb = 2;
        d.multiplicatorProb = 2; d.propellerProb = 1;
        d.increaseNMoves = 25; d.stepsBallInc = 3; d.nextStepsBallInc = 10;
        d.startNextStepsToNextBallIncrease = 10; d.startStepsToNextBallIncrease = 10;
        break;
    case 3: // Difficult
        d.regularColors = 8; d.startBalls = 17;
        d.startNewBallsPerMove = d.currentNewBallsPerMove = d.nextMoveNewBalls = 4;
        d.jokerProb = 3; d.twoColorProb = 2; d.bucketProb = 1; d.dynamiteProb = 1;
        d.multiplicatorProb = 1; d.propellerProb = 4;
        d.increaseNMoves = 25; d.stepsBallInc = 17; d.nextStepsBallInc = 25;
        d.startNextStepsToNextBallIncrease = 0; d.startStepsToNextBallIncrease = 0;
        break;
    case 4: // Pro
        d.regularColors = 9; d.startBalls = 30;
        d.startNewBallsPerMove = d.currentNewBallsPerMove = d.nextMoveNewBalls = 4;
        d.jokerProb = 1; d.twoColorProb = 1; d.bucketProb = 1; d.dynamiteProb = 1;
        d.multiplicatorProb = 1; d.propellerProb = 6;
        d.increaseNMoves = 10; d.stepsBallInc = 3; d.nextStepsBallInc = 10;
        d.startNextStepsToNextBallIncrease = 0; d.startStepsToNextBallIncrease = 0;
        break;
    case 5: // Regular Light Edition
        d.regularColors = 7; d.startBalls = 5;
        d.startNewBallsPerMove = d.currentNewBallsPerMove = d.nextMoveNewBalls = 3;
        d.jokerProb = 12; d.twoColorProb = 4; d.dynamiteProb = 3;
        d.increaseNMoves = 25; d.stepsBallInc = 22; d.nextStepsBallInc = 25;
        d.startNextStepsToNextBallIncrease = 0; d.startStepsToNextBallIncrease = 0;
        break;
    case 6: // Custom / extra level
        d.regularColors = 6; d.startBalls = 10;
        d.startNewBallsPerMove = d.currentNewBallsPerMove = d.nextMoveNewBalls = 3;
        d.jokerProb = 4; d.twoColorProb = 6; d.bucketProb = 1; d.dynamiteProb = 4;
        d.multiplicatorProb = 1; d.propellerProb = 3;
        d.increaseNMoves = 10; d.stepsBallInc = 9; d.nextStepsBallInc = 10;
        d.startNextStepsToNextBallIncrease = 0; d.startStepsToNextBallIncrease = 0;
        break;
    case 7: // Time Based
        d.regularColors = 7; d.startBalls = 15; d.timeBased = true;
        d.startNewBallsPerMove = d.currentNewBallsPerMove = d.nextMoveNewBalls = 3;
        d.jokerProb = 4; d.twoColorProb = 4; d.bucketProb = 2; d.dynamiteProb = 2;
        d.multiplicatorProb = 2; d.propellerProb = 2; d.hourglassProb = 10;
        d.startTimeLeft = d.currentTimeLeft = 150;
        d.increaseNMoves = 20; d.stepsBallInc = 19; d.nextStepsBallInc = 20;
        d.startNextStepsToNextBallIncrease = 0; d.startStepsToNextBallIncrease = 0;
        break;
    default:
        break;
    }
    return d;
}

} // namespace

std::string modeName(int handle) {
    switch (handle) {
    case 0: return "Kids";
    case 1: return "Easy";
    case 2: return "Regular";
    case 3: return "Difficult";
    case 4: return "Pro";
    case 5: return "Regular Light Edition";
    case 6: return "Custom";
    case 7: return "Time Based";
    default: return "Mode " + std::to_string(handle);
    }
}

LevelData defaultLevelData(int handle) {
    return builtin(handle);
}

std::vector<LevelData> loadLevels(const std::string& dataDir, std::string* error) {
    std::vector<LevelData> levels;
    levels.reserve(8);

    for (int i = 0; i < 8; ++i) {
        const std::string fplXmlPath = dataDir + "/fpl_dec/reslev" + std::to_string(i) + ".fpl.xml";
        const std::string xmlPath = dataDir + "/fpl_dec/reslev" + std::to_string(i) + ".xml";
        const std::string fplPath = dataDir + "/fpl/reslev" + std::to_string(i) + ".fpl";
        LevelData d;

        if (fileExists(fplXmlPath)) {
            d = parseLevel(readFile(fplXmlPath), i, fplXmlPath);
        } else if (fileExists(xmlPath)) {
            d = parseLevel(readFile(xmlPath), i, xmlPath);
        }
        if (d.sourceFile.empty() && fileExists(fplPath)) {
            const std::vector<uint8_t> raw = readBytes(fplPath);
            const std::vector<uint8_t> plain = decryptFpl(raw);
            if (!plain.empty()) {
                d = parseLevel(std::string(plain.begin(), plain.end()), i, fplPath);
            }
        }

        if (d.sourceFile.empty()) {
            d = builtin(i);
            d.sourceFile = "(built-in)";
        }
        levels.push_back(std::move(d));
    }

    std::sort(levels.begin(), levels.end(), [](const LevelData& a, const LevelData& b) {
        return a.handle < b.handle;
    });
    if (error) *error = levels.empty() ? "No levels found" : "";
    return levels;
}
