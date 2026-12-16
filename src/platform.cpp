#include "platform.h"

#include <algorithm>
#include <cmath>

namespace {

std::optional<FormFactor> g_forcedFormFactor;
std::optional<Insets> g_simulatedInsets;
FormFactor g_detectedFormFactor = FormFactor::Desktop;

} // namespace

void Platform::applyHints() {
#ifdef __ANDROID__
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS,
                "Portrait PortraitUpsideDown LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
#endif
}

void Platform::setFormFactorOverride(std::optional<FormFactor> ff) {
    g_forcedFormFactor = ff;
}

void Platform::setSimulatedInsets(std::optional<Insets> insets) {
    g_simulatedInsets = insets;
}

void Platform::updateFromWindow(SDL_Window* window, float displayScale) {
#ifdef __ANDROID__
    if (!window) {
        g_detectedFormFactor = FormFactor::Phone;
        return;
    }
    int pixW = 0;
    int pixH = 0;
    SDL_GetWindowSizeInPixels(window, &pixW, &pixH);
    float scale = displayScale;
    if (!(scale > 0.0f) || !std::isfinite(scale)) {
        scale = SDL_GetWindowDisplayScale(window);
    }
    if (!(scale > 0.0f) || !std::isfinite(scale)) {
        const SDL_DisplayID did = SDL_GetDisplayForWindow(window);
        scale = did ? SDL_GetDisplayContentScale(did) : 1.0f;
    }
    if (!(scale > 0.0f) || !std::isfinite(scale)) {
        scale = 1.0f;
    }
    const float smallestDp = float(std::min(pixW, pixH)) / scale;
    g_detectedFormFactor = (smallestDp >= 600.0f) ? FormFactor::Tablet : FormFactor::Phone;
#else
    (void)window;
    (void)displayScale;
    g_detectedFormFactor = FormFactor::Desktop;
#endif
}

bool Platform::isAndroid() {
#ifdef __ANDROID__
    return true;
#else
    return false;
#endif
}

FormFactor Platform::formFactor() {
    if (g_forcedFormFactor.has_value()) {
        return *g_forcedFormFactor;
    }
#ifdef __ANDROID__
    if (g_detectedFormFactor == FormFactor::Desktop) {
        return FormFactor::Phone;
    }
#endif
    return g_detectedFormFactor;
}

bool Platform::isTouchUi() {
    const FormFactor ff = formFactor();
    return ff == FormFactor::Phone || ff == FormFactor::Tablet;
}

std::string Platform::assetRoot() {
#ifdef __ANDROID__
    const char* p = SDL_GetAndroidInternalStoragePath();
    if (p && *p) {
        std::string out(p);
        if (out.back() != '/') out.push_back('/');
        return out;
    }
    return {};
#else
    const char* b = SDL_GetBasePath();
    return b ? std::string(b) : std::string();
#endif
}

Insets Platform::safeInsets(SDL_Window* window) {
    if (g_simulatedInsets.has_value()) {
        return *g_simulatedInsets;
    }
    Insets out{};
    if (!window) return out;
    int winW = 0;
    int winH = 0;
    int pixW = 0;
    int pixH = 0;
    SDL_GetWindowSize(window, &winW, &winH);
    SDL_GetWindowSizeInPixels(window, &pixW, &pixH);
    SDL_Rect safe{};
    if (winW > 0 && winH > 0 && pixW > 0 && pixH > 0 &&
        SDL_GetWindowSafeArea(window, &safe) && safe.w > 0 && safe.h > 0) {
        const float sx = float(pixW) / float(winW);
        const float sy = float(pixH) / float(winH);
        out.left = std::max(0.0f, float(safe.x) * sx);
        out.top = std::max(0.0f, float(safe.y) * sy);
        out.right = std::max(0.0f, float(winW - (safe.x + safe.w)) * sx);
        out.bottom = std::max(0.0f, float(winH - (safe.y + safe.h)) * sy);
    }
    return out;
}
