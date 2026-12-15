#pragma once
#include <string>
#include <vector>

struct LevelData {
    std::string name;
    std::string sourceFile;
    int handle = 0;
    bool timeBased = false;

    int startBalls = 5;
    int minimumRowSize = 5;
    int regularColors = 7;

    int startNewBallsPerMove = 2;
    int currentNewBallsPerMove = 2;
    int nextMoveNewBalls = 2;

    int startUndo = 5;
    int currentUndo = 5;

    int startTimeLeft = 0;
    int currentTimeLeft = 0;

    int increaseNMoves = 0;
    int stepsBallInc = 0;
    int nextStepsBallInc = 0;
    int startNextStepsToNextBallIncrease = 0;
    int startStepsToNextBallIncrease = 0;

    int jokerProb = 0;
    int twoColorProb = 0;
    int bucketProb = 0;
    int dynamiteProb = 0;
    int multiplicatorProb = 0;
    int propellerProb = 0;
    int hourglassProb = 0;
    int magnetProb = 0;
};

// Loads the eight original levels from dataDir/fpl_dec/*.xml or dataDir/fpl/*.fpl.
// If neither is present, the built-in faithful parameter table is used.
std::vector<LevelData> loadLevels(const std::string& dataDir, std::string* error = nullptr);
LevelData defaultLevelData(int handle);

std::string modeName(int handle);
