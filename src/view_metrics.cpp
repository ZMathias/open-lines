#include "view_metrics.h"

#include <algorithm>
#include <cmath>

ViewMetrics computeViewMetrics(int frameW, int frameH, float uiScale,
                               const Insets& physInsets, bool touch) {
    ViewMetrics vm;
    const float us = std::max(0.5f, uiScale);
    vm.logicalW = std::max(320, int(std::ceil(float(std::max(1, frameW)) / us - 1e-4f)));
    vm.logicalH = std::max(240, int(std::ceil(float(std::max(1, frameH)) / us - 1e-4f)));
    vm.insets.left = physInsets.left / us;
    vm.insets.top = physInsets.top / us;
    vm.insets.right = physInsets.right / us;
    vm.insets.bottom = physInsets.bottom / us;
    vm.touch = touch;
    vm.narrow = touch && (vm.logicalW < 520);
    vm.portrait = vm.logicalH > vm.logicalW;
    return vm;
}
