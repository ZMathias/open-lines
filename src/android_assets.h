#pragma once

#include <SDL3/SDL.h>

#include <string>

namespace AndroidAssets {

/// Extracts APK-bundled assets listed in asset_manifest.txt into
/// `<destRoot>/assets/...` on first launch or after an app upgrade.
bool ensureExtracted(SDL_Renderer* renderer, const std::string& destRoot);

} // namespace AndroidAssets
