#pragma once

#include "game.h"
#include "level.h"
#include "ui_types.h"

#include <map>
#include <string>
#include <vector>

/// Persistent storage, platform path discovery, and session serialization helpers.
namespace Persistence {

/// Per-mode sorted top-10 local highscore tables keyed by level handle.
using HighscoreMap = std::map<int, std::vector<HighscoreEntry>>;

/// Returns the default writable preferences directory from SDL_GetPrefPath.
std::string defaultPrefDir();

/// Locates the original game asset directory from CLI, env, or standard relative paths.
std::string findDataDir(const std::string& cliData);

/// Discovers all valid asset packs (e.g., original, hd_2x, hd_4x) under asset roots.
std::vector<AssetPackInfo> discoverAssetPacks(const std::string& currentDataDir);

/// Locates a usable TrueType UI font near dataDir, the executable, or system font paths.
std::string findFont(const std::string& dataDir);

/// Locates a usable Bold TrueType UI font near dataDir, the executable, or system font paths.
std::string findBoldFont(const std::string& dataDir);

/// Returns the current local date formatted as YYYY-MM-DD.
std::string currentDate();

/// Returns the current local month formatted as YYYY-MM.
std::string currentMonth();

/// Returns the default player name derived from OS environment variables or "Player".
std::string defaultPlayerName();

/// Loads user settings and selected level from <prefPath>/settings.txt, clamping all values.
bool loadSettings(const std::string& prefPath, UserSettings& out, int& selectedLevel);

/// Saves user settings and selected level to <prefPath>/settings.txt.
bool saveSettings(const std::string& prefPath, const UserSettings& settings, int selectedLevel);

/// Loads per-mode top-10 local highscores from <prefPath>/highscores.txt.
void loadHighscores(const std::string& prefPath, HighscoreMap& out);

/// Saves per-mode top-10 local highscores to <prefPath>/highscores.txt.
void saveHighscores(const std::string& prefPath, const HighscoreMap& map);

/// Returns true if score > 0 and enters the top 10 for the given mode.
bool qualifiesForTop10(const HighscoreMap& map, int mode, int score);

/// Inserts a highscore entry into mode's table if in the top 10, returning its 0-based rank or -1.
int insertHighscore(HighscoreMap& map, int mode, const std::string& name, int score, const std::string& date);

/// Clears all local highscores in memory and truncates <prefPath>/highscores.txt.
void resetHighscores(const std::string& prefPath, HighscoreMap& map);

/// Loads cumulative all-time statistics from <prefPath>/statistics.txt.
void loadStatistics(const std::string& prefPath, AllTimeStats& out);

/// Saves cumulative all-time statistics to <prefPath>/statistics.txt.
void saveStatistics(const std::string& prefPath, const AllTimeStats& stats);

/// Accumulates counters and histograms from a completed game into all-time stats.
void recordAllTimeStatistics(AllTimeStats& stats, const Game& game);

/// Resets all-time statistics in memory and saves the cleared file.
void resetAllTimeStatistics(const std::string& prefPath, AllTimeStats& stats);

/// Returns the path to the autosaved session file inside prefPath.
std::string sessionPath(const std::string& prefPath);

/// Deletes any saved session file in prefPath.
void clearSession(const std::string& prefPath);

/// Saves an active, idle game session to <prefPath>/session.txt (clears if unstarted or over).
bool saveSession(const std::string& prefPath, const Game& game, int selectedLevel);

/// Loads a saved session from <prefPath>/session.txt, restoring custom mode rules when handle == 6.
bool loadSession(const std::string& prefPath, Game& game, int& selectedLevel,
                 const std::vector<LevelData>& levels, const CustomLevelConfig& custom);

} // namespace Persistence
