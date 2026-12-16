#include "android_assets.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string readManifestText() {
    SDL_IOStream* io = SDL_IOFromFile("asset_manifest.txt", "rb");
    if (!io) return {};
    const Sint64 sz = SDL_GetIOSize(io);
    std::string text;
    if (sz > 0) {
        text.resize(size_t(sz));
        size_t total = 0;
        while (total < text.size()) {
            const size_t got = SDL_ReadIO(io, text.data() + total, text.size() - total);
            if (got == 0) break;
            total += got;
        }
        text.resize(total);
    } else {
        char buf[4096];
        for (;;) {
            const size_t got = SDL_ReadIO(io, buf, sizeof(buf));
            if (got == 0) break;
            text.append(buf, got);
        }
    }
    SDL_CloseIO(io);
    return text;
}

void renderProgress(SDL_Renderer* renderer, float progress) {
    if (!renderer) return;
    int w = 0;
    int h = 0;
    SDL_GetRenderOutputSize(renderer, &w, &h);
    if (w <= 0 || h <= 0) return;

    SDL_SetRenderTarget(renderer, nullptr);
    SDL_SetRenderScale(renderer, 1.0f, 1.0f);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 10, 16, 28, 255);
    SDL_RenderClear(renderer);

    const float barW = std::min(float(w) * 0.72f, 520.0f);
    const float barH = std::max(14.0f, std::min(24.0f, float(h) * 0.025f));
    const float x = (float(w) - barW) * 0.5f;
    const float y = (float(h) - barH) * 0.5f;

    SDL_FRect track{x, y, barW, barH};
    SDL_SetRenderDrawColor(renderer, 26, 40, 66, 255);
    SDL_RenderFillRect(renderer, &track);
    SDL_SetRenderDrawColor(renderer, 78, 126, 188, 255);
    SDL_RenderRect(renderer, &track);

    const float p = std::clamp(progress, 0.0f, 1.0f);
    const float fillW = std::max(0.0f, (barW - 4.0f) * p);
    if (fillW > 0.0f) {
        SDL_FRect fill{x + 2.0f, y + 2.0f, fillW, std::max(1.0f, barH - 4.0f)};
        SDL_SetRenderDrawColor(renderer, 74, 162, 245, 255);
        SDL_RenderFillRect(renderer, &fill);
    }
    SDL_RenderPresent(renderer);
}

bool extractOneFile(const std::string& apkRel, const std::filesystem::path& dstPath) {
    SDL_IOStream* src = SDL_IOFromFile(apkRel.c_str(), "rb");
    if (!src) {
        std::fprintf(stderr, "[android_assets] missing APK asset: %s\n", apkRel.c_str());
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(dstPath.parent_path(), ec);
    const std::filesystem::path tmpPath = dstPath.string() + ".tmp";

    std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
    if (!out) {
        SDL_CloseIO(src);
        std::fprintf(stderr, "[android_assets] failed to open %s\n", tmpPath.c_str());
        return false;
    }

    std::vector<char> buf(65536);
    bool ok = true;
    for (;;) {
        const size_t got = SDL_ReadIO(src, buf.data(), buf.size());
        if (got == 0) {
            if (SDL_GetIOStatus(src) != SDL_IO_STATUS_EOF) {
                ok = false;
            }
            break;
        }
        out.write(buf.data(), std::streamsize(got));
        if (!out) {
            ok = false;
            break;
        }
    }
    out.flush();
    ok = ok && bool(out);
    out.close();
    SDL_CloseIO(src);

    if (!ok) {
        std::filesystem::remove(tmpPath, ec);
        return false;
    }
    std::filesystem::rename(tmpPath, dstPath, ec);
    if (ec) {
        std::filesystem::remove(dstPath, ec);
        std::filesystem::rename(tmpPath, dstPath, ec);
    }
    return !ec;
}

} // namespace

namespace AndroidAssets {

bool ensureExtracted(SDL_Renderer* renderer, const std::string& destRoot) {
    namespace fs = std::filesystem;
    if (destRoot.empty()) return false;

    const std::string manifest = readManifestText();
    if (manifest.empty()) {
        std::fprintf(stderr, "[android_assets] asset_manifest.txt missing or empty\n");
        return false;
    }

    std::string version;
    std::vector<std::pair<std::string, uint64_t>> entries;
    uint64_t totalBytes = 0;

    std::istringstream iss(manifest);
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (line.rfind("version=", 0) == 0) {
            version = line.substr(8);
            continue;
        }
        const size_t tab = line.find('\t');
        const std::string rel = (tab == std::string::npos) ? line : line.substr(0, tab);
        uint64_t sz = 0;
        if (tab != std::string::npos) {
            try { sz = std::stoull(line.substr(tab + 1)); } catch (...) { sz = 0; }
        }
        if (!rel.empty()) {
            entries.emplace_back(rel, sz);
            totalBytes += std::max<uint64_t>(sz, 1);
        }
    }

    const fs::path rootPath(destRoot);
    const fs::path stampPath = rootPath / "assets" / ".stamp";
    if (!version.empty()) {
        std::ifstream stampIn(stampPath);
        std::string cur;
        if (std::getline(stampIn, cur)) {
            if (!cur.empty() && cur.back() == '\r') cur.pop_back();
            if (cur == version) {
                return true;
            }
        }
    }

    renderProgress(renderer, 0.0f);
    uint64_t doneBytes = 0;
    Uint64 lastPaintMs = SDL_GetTicks();

    for (size_t i = 0; i < entries.size(); ++i) {
        const std::string& rel = entries[i].first;
        const fs::path dst = rootPath / fs::path(rel);
        if (!extractOneFile(rel, dst)) {
            return false;
        }
        doneBytes += std::max<uint64_t>(entries[i].second, 1);

        const Uint64 now = SDL_GetTicks();
        if (now - lastPaintMs >= 45 || i + 1 == entries.size()) {
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_EVENT_QUIT || ev.type == SDL_EVENT_TERMINATING) {
                    return false;
                }
            }
            const float progress = totalBytes > 0 ? float(doneBytes) / float(totalBytes) : 1.0f;
            renderProgress(renderer, progress);
            lastPaintMs = now;
        }
    }

    std::error_code ec;
    fs::create_directories(stampPath.parent_path(), ec);
    const fs::path stampTmp = stampPath.string() + ".tmp";
    {
        std::ofstream stampOut(stampTmp, std::ios::trunc);
        if (!stampOut) return false;
        stampOut << version << '\n';
        stampOut.flush();
        if (!stampOut) return false;
    }
    fs::rename(stampTmp, stampPath, ec);
    if (ec) {
        fs::remove(stampPath, ec);
        fs::rename(stampTmp, stampPath, ec);
    }
    return !ec;
}

} // namespace AndroidAssets
