#include "app.h"
#include "platform.h"

#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {

void printUsage(const char* argv0) {
    std::printf(
        "Arcade Lines - Open Source Port\n"
        "Usage: %s [options]\n"
        "  --data <dir>        Path to the original Arcade Lines install (or assets/original)\n"
        "  --mode <0-7>        Start mode for --screenshot (default 2)\n"
        "  --size <0-3>        Graphics size override (0=auto, 1=Set1, 2=Set2, 3=Set3)\n"
        "  --window <WxH>      Override initial window size (e.g. 1920x1080)\n"
        "  --scale <f>         Override UI/system display scale factor\n"
        "  --form-factor <m>   Force layout form factor: desktop, phone, or tablet\n"
        "  --insets <l,t,r,b>  Simulate safe-area insets in pixels\n"
        "  --seed <n>          Deterministic RNG seed\n"
        "  --fullscreen        Start in fullscreen\n"
        "  --mute              Start muted\n"
        "  --screenshot <file> Render one frame to a BMP and exit\n"
        "  --moves <n>         With --screenshot, play n random legal moves first\n"
        "  --screen <name>     With --screenshot: game, score, statistics, statistics-rows,\n"
        "                      statistics-combos, highscores, gameover, custom, tutorial,\n"
        "                      hint, nameentry, personal, confirm, strategy, rules, about\n"
        "  --path-demo         With --screenshot: select a piece and show a light-blue route\n"
        "  --move-demo         With --screenshot: move along a route and capture mid-animation\n"
        "  --menu-path <i,j>   With --screenshot: open a menu path (top,child,...)\n"
        "  --menu-action <id>  With --screenshot: invoke a menu action id\n"
    "  --selftest          Run headless game-logic checks and exit\n"
        "  --rules-test        Run deterministic scoring/special-piece tests and exit\n"
        "  --layout-test       Run responsive phone/tablet layout geometry tests and exit\n"
        "  --help              Show this help\n",
        argv0);
}

} // namespace

int main(int argc, char** argv) {
    std::string dataDir;
    std::string screenshotPath;
    std::string screenshotScreen = "game";
    int mode = 2;
    int cliSize = 0;
    int cliWinW = 0;
    int cliWinH = 0;
    float cliScale = 0.0f;
    std::optional<FormFactor> cliFormFactor;
    std::optional<Insets> cliInsets;
    int moves = 0;
    uint32_t seed = 0;
    bool fullscreen = false;
    bool mute = false;
    bool selfTest = false;
    bool rulesTest = false;
    bool layoutTest = false;
    bool pathDemo = false;
    bool moveDemo = false;
    std::vector<int> menuPath;
    int menuAction = 0;

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&](std::string& out) {
            if (i + 1 < argc) out = argv[++i];
        };
        if (a == "--data") next(dataDir);
        else if (a == "--screenshot") next(screenshotPath);
        else if (a == "--screen") next(screenshotScreen);
        else if (a == "--mode") {
            std::string v;
            next(v);
            try { mode = std::stoi(v); } catch (...) {}
        } else if (a == "--size") {
            std::string v;
            next(v);
            try { cliSize = std::stoi(v); } catch (...) {}
        } else if (a == "--window") {
            std::string v;
            next(v);
            const size_t sep = v.find_first_of("xX");
            if (sep != std::string::npos) {
                try {
                    const int w = std::stoi(v.substr(0, sep));
                    const int h = std::stoi(v.substr(sep + 1));
                    if (w > 0 && h > 0) {
                        cliWinW = w;
                        cliWinH = h;
                    }
                } catch (...) {}
            }
        } else if (a == "--scale") {
            std::string v;
            next(v);
            try {
                const float s = std::stof(v);
                if (s > 0.0f) cliScale = s;
            } catch (...) {}
        } else if (a == "--form-factor") {
            std::string v;
            next(v);
            for (char& c : v) c = char(std::tolower(static_cast<unsigned char>(c)));
            if (v == "desktop") cliFormFactor = FormFactor::Desktop;
            else if (v == "phone") cliFormFactor = FormFactor::Phone;
            else if (v == "tablet") cliFormFactor = FormFactor::Tablet;
        } else if (a == "--insets") {
            std::string v;
            next(v);
            float vals[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            std::stringstream ss(v);
            std::string part;
            int idx = 0;
            while (idx < 4 && std::getline(ss, part, ',')) {
                try { vals[idx] = std::max(0.0f, std::stof(part)); } catch (...) {}
                ++idx;
            }
            if (idx == 4) {
                cliInsets = Insets{vals[0], vals[1], vals[2], vals[3]};
            }
        } else if (a == "--moves") {
            std::string v;
            next(v);
            try { moves = std::stoi(v); } catch (...) {}
        } else if (a == "--seed") {
            std::string v;
            next(v);
            try { seed = uint32_t(std::stoul(v)); } catch (...) {}
        } else if (a == "--fullscreen") fullscreen = true;
        else if (a == "--mute") mute = true;
        else if (a == "--selftest") selfTest = true;
        else if (a == "--rules-test") rulesTest = true;
        else if (a == "--layout-test") layoutTest = true;
        else if (a == "--path-demo") pathDemo = true;
        else if (a == "--move-demo") moveDemo = true;
        else if (a == "--menu-path") {
            std::string v;
            next(v);
            std::stringstream ss(v);
            std::string part;
            while (std::getline(ss, part, ',')) {
                try { menuPath.push_back(std::stoi(part)); } catch (...) {}
            }
        } else if (a == "--menu-action") {
            std::string v;
            next(v);
            try { menuAction = std::stoi(v); } catch (...) {}
        } else if (a == "--help" || a == "-h") {
            printUsage(argv[0]);
            return 0;
        }
    }

    Platform::setFormFactorOverride(cliFormFactor);
    Platform::setSimulatedInsets(cliInsets);

    const bool ephemeral = selfTest || rulesTest || layoutTest || !screenshotPath.empty();
    App app;
    if (cliWinW > 0 && cliWinH > 0) app.setCliWindowSize(cliWinW, cliWinH);
    if (cliScale > 0.0f) app.setCliScale(cliScale);
    if (seed != 0) app.setCliSeed(seed);
    if (!app.init(dataDir, fullscreen, mute, cliSize, ephemeral)) {
        app.shutdown();
        return 1;
    }

    if (selfTest || rulesTest || layoutTest) {
        int rc = 0;
        if (selfTest) rc |= app.selfTest();
        if (rulesTest) rc |= app.rulesTest();
        if (layoutTest) rc |= app.layoutTest();
        app.shutdown();
        return rc;
    }

    if (!screenshotPath.empty()) {
        app.setPathDemo(pathDemo);
        app.setMoveDemo(moveDemo);
        app.setMenuPath(menuPath);
        if (menuAction != 0) app.activateMenuForTest(menuAction);
        const int rc = app.screenshot(screenshotPath, mode, seed, moves, screenshotScreen);
        app.shutdown();
        return rc;
    }

    const int rc = app.run();
    app.shutdown();
    return rc;
}
