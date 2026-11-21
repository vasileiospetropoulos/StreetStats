#pragma once

#include "core/DashboardController.h"
#include "game/GameStateSnapshot.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace StreetStats {

enum class DashboardVisualRole : std::uint8_t {
    CharcoalBackground,
    CharcoalSurface,
    OliveAccent,
    KhakiAccent,
    BeigeText,
    OffWhiteText
};

struct DashboardThemeViewModel {
    DashboardVisualRole background = DashboardVisualRole::CharcoalBackground;
    DashboardVisualRole surface = DashboardVisualRole::CharcoalSurface;
    DashboardVisualRole primaryAccent = DashboardVisualRole::OliveAccent;
    DashboardVisualRole secondaryAccent = DashboardVisualRole::KhakiAccent;
    DashboardVisualRole primaryText = DashboardVisualRole::OffWhiteText;
    DashboardVisualRole secondaryText = DashboardVisualRole::BeigeText;
    bool compactLayout = true;
};

struct DashboardHeaderViewModel {
    std::string brandText;
    std::string selectedTabLabel;
    std::string modeLabel;
    bool compactBrandingAreaReserved = true;
};

struct ValuePresentation {
    ValueStatus status = ValueStatus::NotAvailable;
    std::string formattedValue;
    std::string statusLabel = "NOT AVAILABLE";
};

struct InformationRowViewModel {
    std::string label;
    ValuePresentation value;
};

struct InformationSectionViewModel {
    std::string title;
    std::vector<InformationRowViewModel> rows;
};

struct TabNavigationViewModel {
    DashboardTab tab = DashboardTab::Player;
    std::string label;
    std::size_t position = 0;
    bool selected = false;
};

struct DashboardTabViewModel {
    DashboardTab tab = DashboardTab::Player;
    std::string label;
    std::vector<InformationSectionViewModel> sections;
};

struct DashboardViewModel {
    bool visible = false;
    DashboardMode mode = DashboardMode::Auto;
    DashboardTab selectedTab = DashboardTab::Player;
    SnapshotStatus snapshotStatus = SnapshotStatus::Unavailable;
    DashboardHeaderViewModel header;
    DashboardThemeViewModel theme;
    std::array<TabNavigationViewModel, 5> navigation;
    std::array<DashboardTabViewModel, 5> tabs;
};

class DashboardPresenter final {
public:
    [[nodiscard]] static DashboardViewModel Build(
        const DashboardController& controller,
        const GameStateSnapshot& snapshot);
};

[[nodiscard]] std::string_view DashboardTabLabel(DashboardTab tab) noexcept;
[[nodiscard]] std::string_view DashboardModeLabel(DashboardMode mode) noexcept;
[[nodiscard]] std::string_view ValueStatusLabel(ValueStatus status) noexcept;

} // namespace StreetStats
