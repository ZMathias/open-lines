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
    d.sourceFile = source;

    size_t p = xml.find("<FivepLevel");
    if (p == std::string::npos) return d;
    size_t e = xml.find('>', p);
    if (e == std::string::npos) return d;
    const std::string tag = xml.substr(p, e - p + 1);

    d.handle = attrInt(tag, "i_handle", fallbackHandle);
    d.timeBased = attrInt(tag, "i_istimebased", 0) != 0;
    d.startBalls = attrInt(tag, "i_startballs", d.startBalls);
    d.minimumRowSize = attrInt(tag, "i_minimumrowsize", d.minimumRowSize);
    d.regularColors = attrInt(tag, "i_regballcolors", d.regularColors);
    d.startNewBallsPerMove = attrInt(tag, "i_startnewballspermove", d.startNewBallsPerMove);
    d.currentNewBallsPerMove = attrInt(tag, "i_currentnewballspermove", d.startNewBallsPerMove);
    d.nextMoveNewBalls = attrInt(tag, "i_nextmovenewballs", d.currentNewBallsPerMove);
    d.startUndo = attrInt(tag, "i_startundo", d.startUndo);
    d.currentUndo = attrInt(tag, "i_currentundo", d.startUndo);
    d.startTimeLeft = attrInt(tag, "i_starttimeleft", 0);
    d.currentTimeLeft = attrInt(tag, "i_currenttimeleft", d.startTimeLeft);
    d.increaseNMoves = attrInt(tag, "i_increasenmoves", 0);
    d.stepsBallInc = attrInt(tag, "i_stepsballinc", 0);
    d.nextStepsBallInc = attrInt(tag, "i_nextstepsballinc", 0);
    d.startNextStepsToNextBallIncrease = attrInt(tag, "i_startnextstepstonextballincrease", 0);
    d.startStepsToNextBallIncrease = attrInt(tag, "i_startstepstonextballincrease", 0);
    d.jokerProb = attrInt(tag, "i_jokerprob", 0);
    d.twoColorProb = attrInt(tag, "i_twocolorprob", 0);
    d.bucketProb = attrInt(tag, "i_bucketprob", 0);
    d.dynamiteProb = attrInt(tag, "i_dynamiteprob", 0);
    d.multiplicatorProb = attrInt(tag, "i_multiplicatorprob", 0);
    d.propellerProb = attrInt(tag, "i_propellerprob", 0);
    d.hourglassProb = attrInt(tag, "i_hourglassprob", 0);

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
        d.startNewBallsPerMove = d.currentNewBallsPerMove = d.nextMoveNewBalls = 5;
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

std::vector<LevelData> loadLevels(const std::string& dataDir, std::string* error) {
    std::vector<LevelData> levels;
    levels.reserve(8);

    for (int i = 0; i < 8; ++i) {
        const std::string xmlPath = dataDir + "/fpl_dec/reslev" + std::to_string(i) + ".xml";
        const std::string fplPath = dataDir + "/fpl/reslev" + std::to_string(i) + ".fpl";
        LevelData d;

        if (fileExists(xmlPath)) {
            d = parseLevel(readFile(xmlPath), i, xmlPath);
        } else if (fileExists(fplPath)) {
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
