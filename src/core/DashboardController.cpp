#include "core/DashboardController.h"

#include <algorithm>

namespace StreetStats {

DashboardController::DashboardController(
    const std::chrono::milliseconds contextSwitchDelay,
    const DashboardMode initialMode) noexcept
    : contextSwitchDelay_(std::max(contextSwitchDelay, std::chrono::milliseconds::zero())),
      mode_(initialMode) {}

void DashboardController::ToggleVisibility() noexcept {
    isVisible_ = !isVisible_;
}

void DashboardController::SelectTab(const DashboardTab tab) noexcept {
    mode_ = DashboardMode::Manual;
    selectedTab_ = tab;
    pendingAutoTab_.reset();
}

void DashboardController::SetMode(const DashboardMode mode) noexcept {
    if (mode_ == mode) {
        return;
    }

    mode_ = mode;
    pendingAutoTab_.reset();
}

void DashboardController::UpdateAutoContext(
    const GameStateContext& context,
    const std::chrono::steady_clock::time_point now) noexcept {
    if (mode_ != DashboardMode::Auto || !context.isValid) {
        pendingAutoTab_.reset();
        return;
    }

    const DashboardTab desiredTab = ResolveContext(context);
    if (!pendingAutoTab_.has_value() || *pendingAutoTab_ != desiredTab) {
        pendingAutoTab_ = desiredTab;
        pendingSince_ = now;
    }

    if (now - pendingSince_ >= contextSwitchDelay_) {
        selectedTab_ = desiredTab;
    }
}

bool DashboardController::IsVisible() const noexcept {
    return isVisible_;
}

DashboardTab DashboardController::SelectedTab() const noexcept {
    return selectedTab_;
}

DashboardMode DashboardController::Mode() const noexcept {
    return mode_;
}

DashboardTab DashboardController::ResolveContext(const GameStateContext& context) noexcept {
    if (context.isInVehicle) {
        return DashboardTab::Vehicle;
    }

    if (context.hasActiveWeapon) {
        return DashboardTab::Weapon;
    }

    if (context.isInsideInterior) {
        return DashboardTab::World;
    }

    return DashboardTab::Player;
}

} // namespace StreetStats
