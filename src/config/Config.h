#pragma once

#include "core/DashboardController.h"

#include <chrono>
#include <string>

namespace StreetStats {

struct Config {
    bool enabled = true;
    unsigned int toggleVirtualKey = 0x79;
    DashboardMode defaultMode = DashboardMode::Auto;
    std::chrono::milliseconds contextSwitchDelay{150};
    bool hasInvalidValues = false;

    [[nodiscard]] bool Load(const std::wstring& filePath);
};

} // namespace StreetStats
