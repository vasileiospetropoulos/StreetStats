#pragma once

#include <chrono>
#include <optional>

namespace StreetStats {

enum class DashboardTab {
    Player,
    Vehicle,
    Weapon,
    World,
    Performance
};

enum class DashboardMode {
    Auto,
    Manual
};

struct GameStateContext {
    bool isValid = false;
    bool isInVehicle = false;
    bool hasActiveWeapon = false;
    bool isInsideInterior = false;
};

class DashboardController {
public:
    explicit DashboardController(
        std::chrono::milliseconds contextSwitchDelay = std::chrono::milliseconds(150),
        DashboardMode initialMode = DashboardMode::Auto) noexcept;

    void ToggleVisibility() noexcept;
    void SelectTab(DashboardTab tab) noexcept;
    void SetMode(DashboardMode mode) noexcept;
    void UpdateAutoContext(
        const GameStateContext& context,
        std::chrono::steady_clock::time_point now) noexcept;

    [[nodiscard]] bool IsVisible() const noexcept;
    [[nodiscard]] DashboardTab SelectedTab() const noexcept;
    [[nodiscard]] DashboardMode Mode() const noexcept;

private:
    [[nodiscard]] static DashboardTab ResolveContext(const GameStateContext& context) noexcept;

    std::chrono::milliseconds contextSwitchDelay_;
    DashboardMode mode_;
    DashboardTab selectedTab_ = DashboardTab::Player;
    bool isVisible_ = false;
    std::optional<DashboardTab> pendingAutoTab_;
    std::chrono::steady_clock::time_point pendingSince_{};
};

} // namespace StreetStats
