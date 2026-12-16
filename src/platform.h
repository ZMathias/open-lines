#pragma once

#include <SDL3/SDL.h>

#include <optional>
#include <string>

enum class FormFactor {
    Desktop,
    Tablet,
    Phone
};

struct Insets {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
};

/// Centralizes platform detection, form-factor overrides, safe-area insets,
/// SDL hints, and asset root resolution so mobile layouts can be simulated on desktop.
class Platform {
public:
    static void applyHints();

    static void setFormFactorOverride(std::optional<FormFactor> ff);
    static void setSimulatedInsets(std::optional<Insets> insets);
    static void updateFromWindow(SDL_Window* window, float displayScale = 0.0f);

    static bool isAndroid();
    static FormFactor formFactor();
    static bool isTouchUi();

    static std::string assetRoot();
    static Insets safeInsets(SDL_Window* window);
};
