#pragma once

#include "platform.h"

struct ViewMetrics {
    int logicalW = 578;
    int logicalH = 404;
    Insets insets{}; // in logical dp
    bool touch = false;
    bool narrow = false;   // logicalW < 520
    bool portrait = false;
};

ViewMetrics computeViewMetrics(int frameW, int frameH, float uiScale,
                               const Insets& physInsets, bool touch);
