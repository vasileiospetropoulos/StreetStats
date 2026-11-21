#include "config/Config.h"
#include "core/DashboardController.h"
#include "game/GameStateSnapshot.h"
#include "input/InputManager.h"
#include "logging/Logger.h"
#include "platform/LocalPaths.h"
#include "presentation/DashboardPresentation.h"
#include "plugin/Application.h"
#include "fixtures/SyntheticSnapshots.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <locale>
#include <string>

namespace {

using StreetStats::Config;
using StreetStats::DashboardController;
using StreetStats::DashboardMode;
using StreetStats::DashboardTab;
using StreetStats::GameStateContext;
using Clock = std::chrono::steady_clock;

int failures = 0;
int checks = 0;

void Check(const bool condition, const std::string& description) {
    ++checks;
    if (!condition) {
        std::cerr << "FAIL: " << description << '\n';
        ++failures;
    }
}

GameStateContext ContextFor(const DashboardTab tab) {
    switch (tab) {
    case DashboardTab::Vehicle:
        return GameStateContext{true, true, true, true};
    case DashboardTab::Weapon:
        return GameStateContext{true, false, true, true};
    case DashboardTab::World:
        return GameStateContext{true, false, false, true};
    case DashboardTab::Player:
    case DashboardTab::Performance:
        return GameStateContext{true, false, false, false};
    }

    return {};
}

const char* TabName(const DashboardTab tab) {
    switch (tab) {
    case DashboardTab::Player: return "PLAYER";
    case DashboardTab::Vehicle: return "VEHICLE";
    case DashboardTab::Weapon: return "WEAPON";
    case DashboardTab::World: return "WORLD";
    case DashboardTab::Performance: return "PERFORMANCE";
    }

    return "UNKNOWN";
}

class TemporaryDirectory {
public:
    TemporaryDirectory() {
        wchar_t tempPath[MAX_PATH]{};
        const DWORD length = GetTempPathW(MAX_PATH, tempPath);
        if (length == 0 || length >= MAX_PATH) {
            return;
        }

        const std::wstring base(tempPath, length);
        for (unsigned int attempt = 0; attempt < 32; ++attempt) {
            const std::wstring candidate = base + L"StreetStatsCoreTests_" +
                std::to_wstring(GetCurrentProcessId()) + L"_" + std::to_wstring(attempt);
            if (CreateDirectoryW(candidate.c_str(), nullptr) != 0) {
                path_ = candidate;
                break;
            }
            if (GetLastError() != ERROR_ALREADY_EXISTS) {
                break;
            }
        }
    }

    ~TemporaryDirectory() {
        if (path_.empty()) {
            return;
        }

        const std::wstring dataDirectory = path_ + L"\\StreetStats";
        DeleteFileW((dataDirectory + L"\\StreetStats.ini").c_str());
        DeleteFileW((dataDirectory + L"\\Invalid.ini").c_str());
        DeleteFileW((dataDirectory + L"\\Valid.ini").c_str());
        DeleteFileW((dataDirectory + L"\\StreetStats.log").c_str());
        RemoveDirectoryW(dataDirectory.c_str());
        RemoveDirectoryW(path_.c_str());
    }

    [[nodiscard]] bool IsReady() const noexcept {
        return !path_.empty();
    }

    [[nodiscard]] const std::wstring& Path() const noexcept {
        return path_;
    }

private:
    std::wstring path_;
};

class ScopedLocalAppData {
public:
    explicit ScopedLocalAppData(const std::wstring& replacement) {
        constexpr wchar_t variable[] = L"LOCALAPPDATA";
        const DWORD required = GetEnvironmentVariableW(variable, nullptr, 0);
        if (required != 0) {
            previous_.resize(required);
            const DWORD copied = GetEnvironmentVariableW(variable, previous_.data(), required);
            if (copied == 0 || copied >= required) {
                previous_.clear();
                return;
            }
            previous_.resize(copied);
            hadPrevious_ = true;
        }

        active_ = SetEnvironmentVariableW(variable, replacement.c_str()) != 0;
    }

    ~ScopedLocalAppData() {
        if (!active_) {
            return;
        }
        SetEnvironmentVariableW(L"LOCALAPPDATA", hadPrevious_ ? previous_.c_str() : nullptr);
    }

    [[nodiscard]] bool IsActive() const noexcept {
        return active_;
    }

private:
    std::wstring previous_;
    bool hadPrevious_ = false;
    bool active_ = false;
};

bool WriteTextFile(const std::wstring& path, const std::string& content) {
    const HANDLE file = CreateFileW(
        path.c_str(),
        GENERIC_WRITE,
        0,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    DWORD written = 0;
    const BOOL succeeded = WriteFile(
        file,
        content.data(),
        static_cast<DWORD>(content.size()),
        &written,
        nullptr);
    CloseHandle(file);
    return succeeded != 0 && written == static_cast<DWORD>(content.size());
}

std::string ReadTextFile(const std::wstring& path) {
    const HANDLE file = CreateFileW(
        path.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return {};
    }

    LARGE_INTEGER fileSize{};
    if (GetFileSizeEx(file, &fileSize) == 0 || fileSize.QuadPart < 0 || fileSize.QuadPart > 1024 * 1024) {
        CloseHandle(file);
        return {};
    }

    std::string content(static_cast<size_t>(fileSize.QuadPart), '\0');
    DWORD read = 0;
    const BOOL succeeded = ReadFile(
        file,
        content.data(),
        static_cast<DWORD>(content.size()),
        &read,
        nullptr);
    CloseHandle(file);
    if (succeeded == 0 || read != static_cast<DWORD>(content.size())) {
        return {};
    }
    return content;
}

void TestInputPressEdges() {
    StreetStats::InputManager input;

    Check(!input.UpdateToggleKey(false), "F10 starts released without a false press edge");
    Check(input.UpdateToggleKey(true), "F10 press produces one toggle edge");
    Check(!input.UpdateToggleKey(true), "held F10 does not produce a repeated toggle");
    Check(!input.UpdateToggleKey(true), "continued F10 hold remains a single press");
    Check(!input.UpdateToggleKey(false), "F10 release does not toggle");
    Check(input.UpdateToggleKey(true), "release followed by press produces another toggle");

    Check(!input.UpdateToggleKey(false), "first rapid press can be released");
    Check(input.UpdateToggleKey(true), "first rapid press produces one edge");
    Check(!input.UpdateToggleKey(false), "first rapid release produces no edge");
    Check(input.UpdateToggleKey(true), "second rapid press produces one edge");
    Check(!input.UpdateToggleKey(false), "second rapid release produces no edge");
    Check(input.UpdateToggleKey(true), "third rapid press produces one edge");

    input.Reset();
    Check(!input.UpdateToggleKey(false), "reset input state remains released");
    Check(input.UpdateToggleKey(true), "press after reset creates one new edge");
}

void TestDashboardVisibilityAndDefaults() {
    DashboardController controller;
    Check(!controller.IsVisible(), "dashboard initially starts closed");
    Check(controller.Mode() == DashboardMode::Auto, "AUTO is the default mode");
    Check(controller.SelectedTab() == DashboardTab::Player, "PLAYER is the initial tab");

    controller.ToggleVisibility();
    Check(controller.IsVisible(), "visibility toggle opens the dashboard");
    controller.ToggleVisibility();
    Check(!controller.IsVisible(), "visibility toggle closes the dashboard");
}

void TestAutomaticContextPriority() {
    DashboardController controller(std::chrono::milliseconds::zero());
    const auto now = Clock::time_point{};

    controller.UpdateAutoContext(GameStateContext{true, true, true, true}, now);
    Check(controller.SelectedTab() == DashboardTab::Vehicle,
        "VEHICLE takes priority when vehicle, weapon, and interior states overlap");

    controller.UpdateAutoContext(GameStateContext{true, false, true, true}, now);
    Check(controller.SelectedTab() == DashboardTab::Weapon,
        "WEAPON takes priority over interior while on foot");

    controller.UpdateAutoContext(GameStateContext{true, false, false, true}, now);
    Check(controller.SelectedTab() == DashboardTab::World,
        "WORLD is selected while on foot, unarmed, and inside an interior");

    controller.UpdateAutoContext(GameStateContext{true, false, false, false}, now);
    Check(controller.SelectedTab() == DashboardTab::Player,
        "PLAYER is the fallback for supported on-foot context");
}

void TestTransitionsBetweenAllContexts() {
    constexpr std::array<DashboardTab, 4> tabs{
        DashboardTab::Player,
        DashboardTab::World,
        DashboardTab::Weapon,
        DashboardTab::Vehicle
    };

    for (const DashboardTab source : tabs) {
        DashboardController controller(std::chrono::milliseconds::zero());
        controller.UpdateAutoContext(ContextFor(source), Clock::time_point{});
        Check(controller.SelectedTab() == source,
            std::string("context setup selects ") + TabName(source));

        int tick = 1;
        for (const DashboardTab destination : tabs) {
            controller.UpdateAutoContext(
                ContextFor(destination),
                Clock::time_point{} + std::chrono::milliseconds(tick++));
            Check(controller.SelectedTab() == destination,
                std::string("transition ") + TabName(source) + " to " + TabName(destination) + " is handled");
        }
    }
}

void TestManualModeAndReturnToAuto() {
    DashboardController controller(std::chrono::milliseconds(150));
    const auto start = Clock::time_point{};

    controller.UpdateAutoContext(ContextFor(DashboardTab::Vehicle), start);
    controller.UpdateAutoContext(ContextFor(DashboardTab::Vehicle), start + std::chrono::milliseconds(150));
    Check(controller.SelectedTab() == DashboardTab::Vehicle, "valid auto context applies after its delay");

    controller.SelectTab(DashboardTab::Performance);
    Check(controller.Mode() == DashboardMode::Manual, "manual tab selection switches mode to MANUAL");
    Check(controller.SelectedTab() == DashboardTab::Performance, "manual tab selection is applied immediately");

    controller.UpdateAutoContext(ContextFor(DashboardTab::World), start + std::chrono::seconds(1));
    controller.UpdateAutoContext(ContextFor(DashboardTab::Weapon), start + std::chrono::seconds(2));
    controller.UpdateAutoContext(GameStateContext{}, start + std::chrono::seconds(3));
    Check(controller.SelectedTab() == DashboardTab::Performance,
        "manual selection persists across changed and unavailable game contexts");

    controller.SetMode(DashboardMode::Auto);
    Check(controller.Mode() == DashboardMode::Auto, "explicit mode change restores AUTO");
    controller.UpdateAutoContext(ContextFor(DashboardTab::Weapon), start + std::chrono::seconds(4));
    Check(controller.SelectedTab() == DashboardTab::Performance,
        "returning to AUTO waits for a fresh stable context");
    controller.UpdateAutoContext(
        ContextFor(DashboardTab::Weapon),
        start + std::chrono::seconds(4) + std::chrono::milliseconds(149));
    Check(controller.SelectedTab() == DashboardTab::Performance,
        "AUTO context remains pending before its stabilization delay");
    controller.UpdateAutoContext(
        ContextFor(DashboardTab::Weapon),
        start + std::chrono::seconds(4) + std::chrono::milliseconds(150));
    Check(controller.SelectedTab() == DashboardTab::Weapon,
        "AUTO selection resumes once the returned context stabilizes");

    controller.SetMode(DashboardMode::Manual);
    controller.SelectTab(DashboardTab::World);
    Check(controller.Mode() == DashboardMode::Manual, "MANUAL mode can be selected directly");
    Check(controller.SelectedTab() == DashboardTab::World, "MANUAL mode retains its selected tab");
}

void TestContextStabilizationAndNoFlicker() {
    DashboardController controller(std::chrono::milliseconds(150));
    const auto start = Clock::time_point{};

    controller.UpdateAutoContext(ContextFor(DashboardTab::Vehicle), start);
    controller.UpdateAutoContext(ContextFor(DashboardTab::Vehicle), start + std::chrono::milliseconds(149));
    Check(controller.SelectedTab() == DashboardTab::Player,
        "candidate context does not switch before the full stabilization delay");
    controller.UpdateAutoContext(ContextFor(DashboardTab::Vehicle), start + std::chrono::milliseconds(150));
    Check(controller.SelectedTab() == DashboardTab::Vehicle,
        "candidate context switches at the stabilization boundary");

    controller.UpdateAutoContext(ContextFor(DashboardTab::Weapon), start + std::chrono::milliseconds(200));
    controller.UpdateAutoContext(ContextFor(DashboardTab::Weapon), start + std::chrono::milliseconds(349));
    Check(controller.SelectedTab() == DashboardTab::Vehicle,
        "new context remains pending until its full delay has elapsed");

    controller.UpdateAutoContext(ContextFor(DashboardTab::Vehicle), start + std::chrono::milliseconds(350));
    controller.UpdateAutoContext(ContextFor(DashboardTab::Vehicle), start + std::chrono::milliseconds(500));
    Check(controller.SelectedTab() == DashboardTab::Vehicle,
        "brief context noise returning to the selected tab causes no visible flicker");

    controller.UpdateAutoContext(ContextFor(DashboardTab::Weapon), start + std::chrono::milliseconds(600));
    controller.UpdateAutoContext(ContextFor(DashboardTab::Weapon), start + std::chrono::milliseconds(750));
    Check(controller.SelectedTab() == DashboardTab::Weapon,
        "stable context replaces the tab after the renewed delay");

    controller.UpdateAutoContext(ContextFor(DashboardTab::World), start + std::chrono::milliseconds(800));
    controller.UpdateAutoContext(GameStateContext{}, start + std::chrono::milliseconds(949));
    controller.UpdateAutoContext(ContextFor(DashboardTab::World), start + std::chrono::milliseconds(950));
    controller.UpdateAutoContext(ContextFor(DashboardTab::World), start + std::chrono::milliseconds(1099));
    Check(controller.SelectedTab() == DashboardTab::Weapon,
        "unavailable context cancels pending changes and restarts stabilization");
    controller.UpdateAutoContext(ContextFor(DashboardTab::World), start + std::chrono::milliseconds(1100));
    Check(controller.SelectedTab() == DashboardTab::World,
        "restarted context applies only after a new full delay");
}

void TestZeroAndNegativeContextDelays() {
    DashboardController zeroDelay(std::chrono::milliseconds::zero());
    zeroDelay.UpdateAutoContext(ContextFor(DashboardTab::Weapon), Clock::time_point{});
    Check(zeroDelay.SelectedTab() == DashboardTab::Weapon, "zero delay applies a valid context immediately");

    DashboardController negativeDelay(std::chrono::milliseconds(-5));
    negativeDelay.UpdateAutoContext(ContextFor(DashboardTab::World), Clock::time_point{});
    Check(negativeDelay.SelectedTab() == DashboardTab::World, "negative delay is clamped to zero");
}

void TestSnapshotAvailabilityContract() {
    const StreetStats::GameStateSnapshot emptySnapshot{};
    Check(emptySnapshot.status == StreetStats::SnapshotStatus::Unavailable,
        "default snapshot explicitly represents unavailable data");
    Check(!emptySnapshot.IsValid(), "unavailable snapshot is not valid");
    Check(!emptySnapshot.player.has_value(), "unavailable snapshot has no player data");
    Check(!emptySnapshot.vehicle.has_value(), "unavailable snapshot has no vehicle data");
    Check(!emptySnapshot.weapon.has_value(), "unavailable snapshot has no weapon data");
    Check(!emptySnapshot.world.has_value(), "unavailable snapshot has no world data");
    Check(!emptySnapshot.performance.has_value(), "unavailable snapshot has no performance data");

    StreetStats::PlayerSnapshot player;
    Check(!player.health.HasValue(), "unprovided player health remains explicitly unavailable");
    Check(player.health.Status() == StreetStats::ValueStatus::NotAvailable,
        "unprovided player health has an explicit not-available status");
    Check(!player.isInVehicle.HasValue(), "unprovided vehicle context remains explicitly unavailable");

    StreetStats::NullGameStateProvider provider;
    const auto providedSnapshot = provider.GetSnapshot();
    Check(providedSnapshot.status == StreetStats::SnapshotStatus::Unavailable,
        "null provider returns an unavailable snapshot");
    Check(!providedSnapshot.IsValid(), "null provider never claims valid game state");

    StreetStats::GameStateSnapshot invalidSnapshot;
    invalidSnapshot.status = StreetStats::SnapshotStatus::Invalid;
    Check(!invalidSnapshot.IsValid(), "invalid snapshot is rejected by the validity accessor");
}

const StreetStats::DashboardTabViewModel* FindTab(
    const StreetStats::DashboardViewModel& view,
    const DashboardTab tab) {
    for (const auto& candidate : view.tabs) {
        if (candidate.tab == tab) {
            return &candidate;
        }
    }
    return nullptr;
}

const StreetStats::InformationRowViewModel* FindRow(
    const StreetStats::DashboardTabViewModel* tab,
    const std::string& label) {
    if (tab == nullptr) {
        return nullptr;
    }
    for (const auto& section : tab->sections) {
        for (const auto& row : section.rows) {
            if (row.label == label) {
                return &row;
            }
        }
    }
    return nullptr;
}

class CommaNumberPunctuation final : public std::numpunct<char> {
protected:
    char do_decimal_point() const override { return ','; }
    char do_thousands_sep() const override { return '.'; }
    std::string do_grouping() const override { return "\3"; }
};

class ScopedCommaLocale final {
public:
    ScopedCommaLocale()
        : previous_(std::locale()) {
        std::locale::global(std::locale(previous_, new CommaNumberPunctuation));
    }

    ~ScopedCommaLocale() {
        std::locale::global(previous_);
    }

private:
    std::locale previous_;
};

void CheckPresentedRow(
    const StreetStats::DashboardViewModel& view,
    const DashboardTab tab,
    const std::string& rowLabel,
    const StreetStats::ValueStatus expectedStatus,
    const std::string& expectedText,
    const std::string& expectedStatusLabel,
    const std::string& description) {
    const auto* row = FindRow(FindTab(view, tab), rowLabel);
    Check(row != nullptr, description + " row exists");
    if (row == nullptr) {
        return;
    }

    Check(row->value.status == expectedStatus, description + " has the expected availability status");
    Check(row->value.formattedValue == expectedText, description + " has the expected formatted value");
    Check(row->value.statusLabel == expectedStatusLabel, description + " has the expected status label");
}

void TestPresentationModelsAndFormatting() {
    const auto snapshot = StreetStats::TestFixtures::MakeSyntheticDashboardSnapshot();
    const DashboardController controller;
    const auto view = StreetStats::DashboardPresenter::Build(controller, snapshot);

    Check(view.snapshotStatus == StreetStats::SnapshotStatus::Valid,
        "presentation model carries the source snapshot status");
    Check(!view.visible, "presentation model carries initial dashboard visibility");
    Check(view.mode == DashboardMode::Auto, "presentation model carries the AUTO mode");
    Check(view.selectedTab == DashboardTab::Player, "presentation model carries selected tab state");
    Check(view.header.brandText == "StreetStats", "header contains the StreetStats brand label");
    Check(view.header.selectedTabLabel == "PLAYER", "header shows the selected tab label");
    Check(view.header.modeLabel == "AUTO", "header distinguishes AUTO mode");
    Check(view.header.compactBrandingAreaReserved, "header reserves a compact branding area");
    Check(view.theme.compactLayout, "theme describes a compact information layout");
    Check(view.theme.background == StreetStats::DashboardVisualRole::CharcoalBackground,
        "theme exposes the charcoal background role");
    Check(view.theme.primaryAccent == StreetStats::DashboardVisualRole::OliveAccent,
        "theme exposes the olive accent role");
    Check(view.theme.secondaryAccent == StreetStats::DashboardVisualRole::KhakiAccent,
        "theme exposes the khaki accent role");
    Check(view.theme.primaryText == StreetStats::DashboardVisualRole::OffWhiteText,
        "theme exposes the off-white text role");
    Check(view.theme.secondaryText == StreetStats::DashboardVisualRole::BeigeText,
        "theme exposes the beige text role");

    constexpr std::array<DashboardTab, 5> expectedTabs{
        DashboardTab::Player,
        DashboardTab::Vehicle,
        DashboardTab::Weapon,
        DashboardTab::World,
        DashboardTab::Performance
    };
    constexpr std::array<const char*, 5> expectedLabels{
        "PLAYER", "VEHICLE", "WEAPON", "WORLD", "PERFORMANCE"
    };
    Check(view.tabs.size() == expectedTabs.size(), "all five tab presentation models are generated");
    Check(view.navigation.size() == expectedTabs.size(), "navigation metadata is generated for all five tabs");
    for (std::size_t index = 0; index < expectedTabs.size(); ++index) {
        Check(view.tabs[index].tab == expectedTabs[index], "tab models preserve the established order");
        Check(view.tabs[index].label == expectedLabels[index], "tab model uses its English label");
        Check(view.navigation[index].tab == expectedTabs[index], "navigation preserves the established order");
        Check(view.navigation[index].label == expectedLabels[index], "navigation uses its English label");
        Check(view.navigation[index].position == index, "navigation exposes its stable position");
        Check(view.navigation[index].selected == (expectedTabs[index] == DashboardTab::Player),
            "navigation selection matches the controller");
    }

    using StreetStats::ValueStatus;
    CheckPresentedRow(view, DashboardTab::Player, "Health", ValueStatus::Available,
        "87.5", "AVAILABLE", "player health");
    CheckPresentedRow(view, DashboardTab::Player, "Money", ValueStatus::Available,
        "1,234,567", "AVAILABLE", "money grouping");
    CheckPresentedRow(view, DashboardTab::Player, "Position X", ValueStatus::Available,
        "120.50", "AVAILABLE", "coordinate precision");
    CheckPresentedRow(view, DashboardTab::Player, "Position Y", ValueStatus::Available,
        "-45.25", "AVAILABLE", "negative coordinate formatting");
    CheckPresentedRow(view, DashboardTab::Player, "Heading", ValueStatus::Available,
        "90.0 deg", "AVAILABLE", "heading formatting");
    CheckPresentedRow(view, DashboardTab::Player, "Player state", ValueStatus::Available,
        "ON FOOT [SYNTHETIC]", "AVAILABLE", "player state");
    CheckPresentedRow(view, DashboardTab::Vehicle, "Speed", ValueStatus::Available,
        "72.0 km/h", "AVAILABLE", "vehicle speed conversion and unit");
    CheckPresentedRow(view, DashboardTab::Vehicle, "Engine", ValueStatus::Available,
        "ON", "AVAILABLE", "vehicle engine state");
    CheckPresentedRow(view, DashboardTab::Vehicle, "Driver / passenger", ValueStatus::Available,
        "DRIVER", "AVAILABLE", "vehicle occupant role");
    CheckPresentedRow(view, DashboardTab::Weapon, "Weapon ID", ValueStatus::Available,
        "24", "AVAILABLE", "weapon ID formatting");
    CheckPresentedRow(view, DashboardTab::Weapon, "Current ammunition", ValueStatus::Available,
        "12", "AVAILABLE", "weapon ammunition formatting");
    CheckPresentedRow(view, DashboardTab::World, "In-game time", ValueStatus::Available,
        "09:05", "AVAILABLE", "zero-padded world time");
    CheckPresentedRow(view, DashboardTab::World, "Interior / exterior", ValueStatus::Available,
        "EXTERIOR", "AVAILABLE", "world interior state");
    CheckPresentedRow(view, DashboardTab::Performance, "FPS", ValueStatus::Available,
        "59.9 FPS", "AVAILABLE", "FPS formatting and unit");
    CheckPresentedRow(view, DashboardTab::Performance, "Frame time", ValueStatus::Available,
        "16.68 ms", "AVAILABLE", "frame-time formatting and unit");
}

void TestPresentationFormattingIgnoresLocale() {
    std::string coordinate;
    std::string money;
    {
        const ScopedCommaLocale locale;
        (void)locale;
        const DashboardController controller;
        const auto snapshot = StreetStats::TestFixtures::MakeSyntheticDashboardSnapshot();
        const auto view = StreetStats::DashboardPresenter::Build(controller, snapshot);
        const auto* positionRow = FindRow(FindTab(view, DashboardTab::Player), "Position X");
        const auto* moneyRow = FindRow(FindTab(view, DashboardTab::Player), "Money");
        if (positionRow != nullptr) {
            coordinate = positionRow->value.formattedValue;
        }
        if (moneyRow != nullptr) {
            money = moneyRow->value.formattedValue;
        }
    }

    Check(coordinate == "120.50", "coordinate decimal separator is independent of locale");
    Check(money == "1,234,567", "money grouping separator is independent of locale");
}

void TestPresentationAvailabilityAndInvalidData() {
    using StreetStats::ValueStatus;
    using StreetStats::TestFixtures::MakeSyntheticDashboardSnapshot;
    const DashboardController controller;

    const auto partial = StreetStats::TestFixtures::MakeSyntheticPartialPlayerSnapshot();
    const auto partialView = StreetStats::DashboardPresenter::Build(controller, partial);
    CheckPresentedRow(partialView, DashboardTab::Player, "Health", ValueStatus::Available,
        "73.3", "AVAILABLE", "partial player health");
    CheckPresentedRow(partialView, DashboardTab::Player, "Model ID", ValueStatus::NotAvailable,
        "", "NOT AVAILABLE", "missing player model ID");
    CheckPresentedRow(partialView, DashboardTab::Player, "Money", ValueStatus::NotImplemented,
        "", "NOT IMPLEMENTED", "unimplemented player money");
    CheckPresentedRow(partialView, DashboardTab::Vehicle, "Vehicle name", ValueStatus::NotAvailable,
        "", "NOT AVAILABLE", "missing vehicle section");

    const auto fieldInvalid = StreetStats::TestFixtures::MakeSyntheticInvalidFieldSnapshot();
    const auto fieldInvalidView = StreetStats::DashboardPresenter::Build(controller, fieldInvalid);
    CheckPresentedRow(fieldInvalidView, DashboardTab::Player, "Health", ValueStatus::Invalid,
        "", "INVALID", "non-finite player health");
    CheckPresentedRow(fieldInvalidView, DashboardTab::Player, "Display name", ValueStatus::Available,
        "CJ [SYNTHETIC]", "AVAILABLE", "unrelated valid field in partial-invalid snapshot");

    auto explicitlyInvalidField = MakeSyntheticDashboardSnapshot();
    explicitlyInvalidField.player->money = StreetStats::SnapshotValue<std::int64_t>::Invalid();
    const auto explicitlyInvalidView = StreetStats::DashboardPresenter::Build(controller, explicitlyInvalidField);
    CheckPresentedRow(explicitlyInvalidView, DashboardTab::Player, "Money", ValueStatus::Invalid,
        "", "INVALID", "field explicitly marked invalid by provider");

    const auto invalid = StreetStats::TestFixtures::MakeSyntheticInvalidSnapshot();
    const auto invalidView = StreetStats::DashboardPresenter::Build(controller, invalid);
    CheckPresentedRow(invalidView, DashboardTab::Player, "Health", ValueStatus::Invalid,
        "", "INVALID", "globally invalid snapshot health");
    CheckPresentedRow(invalidView, DashboardTab::Vehicle, "Speed", ValueStatus::Invalid,
        "", "INVALID", "globally invalid snapshot vehicle data");

    const auto performanceUnavailable =
        StreetStats::TestFixtures::MakeSyntheticPerformanceUnavailableSnapshot();
    const auto performanceView = StreetStats::DashboardPresenter::Build(controller, performanceUnavailable);
    CheckPresentedRow(performanceView, DashboardTab::Performance, "FPS", ValueStatus::NotAvailable,
        "", "NOT AVAILABLE", "unavailable performance metric");
    CheckPresentedRow(performanceView, DashboardTab::Performance, "Plugin status", ValueStatus::NotImplemented,
        "", "NOT IMPLEMENTED", "unimplemented plugin status");

    const auto badTime = [] {
        auto snapshot = MakeSyntheticDashboardSnapshot();
        snapshot.world->hour = StreetStats::SnapshotValue<std::uint8_t>::Available(24);
        return snapshot;
    }();
    const auto badTimeView = StreetStats::DashboardPresenter::Build(controller, badTime);
    CheckPresentedRow(badTimeView, DashboardTab::World, "In-game time", ValueStatus::Invalid,
        "", "INVALID", "out-of-range game time");

    const auto negativeFrameTime = [] {
        auto snapshot = MakeSyntheticDashboardSnapshot();
        snapshot.performance->frameTimeMilliseconds = StreetStats::SnapshotValue<double>::Available(-0.01);
        return snapshot;
    }();
    const auto negativeFrameTimeView = StreetStats::DashboardPresenter::Build(controller, negativeFrameTime);
    CheckPresentedRow(negativeFrameTimeView, DashboardTab::Performance, "Frame time", ValueStatus::Invalid,
        "", "INVALID", "negative frame time");

    const auto blankText = [] {
        auto snapshot = MakeSyntheticDashboardSnapshot();
        snapshot.player->currentZone = StreetStats::SnapshotValue<std::string>::Available("   ");
        return snapshot;
    }();
    const auto blankTextView = StreetStats::DashboardPresenter::Build(controller, blankText);
    CheckPresentedRow(blankTextView, DashboardTab::Player, "Current zone", ValueStatus::Invalid,
        "", "INVALID", "blank available text");

    const auto fullSnapshot = MakeSyntheticDashboardSnapshot();
    const auto populatedView = StreetStats::DashboardPresenter::Build(controller, fullSnapshot);
    CheckPresentedRow(populatedView, DashboardTab::Player, "Display name", ValueStatus::Available,
        "CJ [SYNTHETIC]", "AVAILABLE", "initial populated snapshot");

    const auto unavailable = StreetStats::TestFixtures::MakeSyntheticUnavailableSnapshot();
    const auto unavailableView = StreetStats::DashboardPresenter::Build(controller, unavailable);
    Check(unavailableView.snapshotStatus == StreetStats::SnapshotStatus::Unavailable,
        "unavailable snapshot status is preserved");
    CheckPresentedRow(unavailableView, DashboardTab::Player, "Display name", ValueStatus::NotAvailable,
        "", "NOT AVAILABLE", "display name after unavailable snapshot");
    CheckPresentedRow(unavailableView, DashboardTab::Performance, "FPS", ValueStatus::NotAvailable,
        "", "NOT AVAILABLE", "performance after unavailable snapshot");
}

void TestPresentationTracksControllerAndSyntheticScenarios() {
    using StreetStats::TestFixtures::MakeSyntheticArmedSnapshot;
    using StreetStats::TestFixtures::MakeSyntheticDrivingSnapshot;
    using StreetStats::TestFixtures::MakeSyntheticInteriorSnapshot;
    using StreetStats::TestFixtures::MakeSyntheticWalkingSnapshot;
    using StreetStats::ValueStatus;

    DashboardController controller(std::chrono::milliseconds::zero());
    const auto start = Clock::time_point{};

    controller.ToggleVisibility();
    controller.UpdateAutoContext(ContextFor(DashboardTab::Vehicle), start);
    auto view = StreetStats::DashboardPresenter::Build(
        controller,
        MakeSyntheticDrivingSnapshot());
    Check(view.visible, "presentation reflects visible dashboard state");
    Check(view.mode == DashboardMode::Auto, "presentation reflects AUTO controller mode");
    Check(view.selectedTab == DashboardTab::Vehicle, "presentation reflects automatic vehicle selection");
    Check(view.header.selectedTabLabel == "VEHICLE", "header follows automatic vehicle selection");
    Check(view.navigation[1].selected, "navigation selection follows automatic vehicle selection");

    controller.SelectTab(DashboardTab::World);
    controller.UpdateAutoContext(ContextFor(DashboardTab::Vehicle), start + std::chrono::seconds(1));
    view = StreetStats::DashboardPresenter::Build(controller, MakeSyntheticInteriorSnapshot());
    Check(view.mode == DashboardMode::Manual, "presentation reflects MANUAL controller mode");
    Check(view.header.modeLabel == "MANUAL", "header clearly labels MANUAL mode");
    Check(view.selectedTab == DashboardTab::World, "manual selection persists while context changes");
    Check(view.navigation[3].selected, "navigation identifies the manually selected tab");
    Check(!view.navigation[1].selected, "navigation does not retain the previous automatic tab");

    controller.SetMode(DashboardMode::Auto);
    controller.UpdateAutoContext(ContextFor(DashboardTab::Player), start + std::chrono::seconds(2));
    view = StreetStats::DashboardPresenter::Build(controller, MakeSyntheticWalkingSnapshot());
    Check(view.mode == DashboardMode::Auto, "presentation reflects return to AUTO");
    Check(view.selectedTab == DashboardTab::Player, "presentation reflects the controller's resumed AUTO tab");

    const auto walking = StreetStats::DashboardPresenter::Build(controller, MakeSyntheticWalkingSnapshot());
    const auto armed = StreetStats::DashboardPresenter::Build(controller, MakeSyntheticArmedSnapshot());
    const auto driving = StreetStats::DashboardPresenter::Build(controller, MakeSyntheticDrivingSnapshot());
    const auto interior = StreetStats::DashboardPresenter::Build(controller, MakeSyntheticInteriorSnapshot());
    CheckPresentedRow(walking, DashboardTab::Player, "Player state", ValueStatus::Available,
        "ON FOOT [SYNTHETIC]", "AVAILABLE", "synthetic walking fixture");
    CheckPresentedRow(armed, DashboardTab::Weapon, "Weapon state", ValueStatus::Available,
        "ARMED [SYNTHETIC]", "AVAILABLE", "synthetic armed fixture");
    CheckPresentedRow(driving, DashboardTab::Vehicle, "Driver / passenger", ValueStatus::Available,
        "DRIVER", "AVAILABLE", "synthetic driving fixture");
    CheckPresentedRow(interior, DashboardTab::World, "Interior / exterior", ValueStatus::Available,
        "INTERIOR", "AVAILABLE", "synthetic interior fixture");

    Check(StreetStats::ValueStatusLabel(ValueStatus::Available) == "AVAILABLE",
        "available status has the required English label");
    Check(StreetStats::ValueStatusLabel(ValueStatus::NotAvailable) == "NOT AVAILABLE",
        "not-available status has the required English label");
    Check(StreetStats::ValueStatusLabel(ValueStatus::Invalid) == "INVALID",
        "invalid status has the required English label");
    Check(StreetStats::ValueStatusLabel(ValueStatus::NotImplemented) == "NOT IMPLEMENTED",
        "not-implemented status has the required English label");
}

void TestConfigurationAndLogging() {
    TemporaryDirectory temporaryDirectory;
    Check(temporaryDirectory.IsReady(), "temporary test directory can be created");
    if (!temporaryDirectory.IsReady()) {
        return;
    }

    ScopedLocalAppData localAppData(temporaryDirectory.Path());
    Check(localAppData.IsActive(), "test can isolate LOCALAPPDATA");
    if (!localAppData.IsActive()) {
        return;
    }

    std::wstring dataDirectory;
    Check(StreetStats::GetDataDirectory(dataDirectory), "local data directory is created successfully");
    if (dataDirectory.empty()) {
        return;
    }
    Check(dataDirectory == temporaryDirectory.Path() + L"\\StreetStats",
        "local data directory is under LOCALAPPDATA\\StreetStats");

    const std::wstring defaultConfigPath = dataDirectory + L"\\StreetStats.ini";
    Config defaults;
    Check(defaults.Load(defaultConfigPath), "missing config file is created and loaded");
    Check(defaults.enabled, "default configuration enables the plugin");
    Check(defaults.toggleVirtualKey == 0x79, "default toggle key is F10 virtual key 121");
    Check(defaults.defaultMode == DashboardMode::Auto, "default configuration mode is AUTO");
    Check(defaults.contextSwitchDelay == std::chrono::milliseconds(150),
        "default context-switch delay is 150 milliseconds");
    Check(!defaults.hasInvalidValues, "generated defaults are not reported as invalid");

    const std::string generatedConfig = ReadTextFile(defaultConfigPath);
    Check(generatedConfig.find("[General]") != std::string::npos,
        "generated config contains the English General section");
    Check(generatedConfig.find("ToggleVirtualKey=121") != std::string::npos,
        "generated config contains the English toggle key setting");

    const std::wstring validConfigPath = dataDirectory + L"\\Valid.ini";
    const std::string validConfigText =
        "[General]\r\n"
        "Enabled=false\r\n"
        "ToggleVirtualKey=0x7B\r\n"
        "DefaultMode=manual\r\n"
        "ContextSwitchDelayMs=3000\r\n";
    Check(WriteTextFile(validConfigPath, validConfigText), "valid-config fixture is written");
    Config parsedConfig;
    Check(parsedConfig.Load(validConfigPath), "valid config values load successfully");
    Check(!parsedConfig.enabled, "boolean false is parsed safely");
    Check(parsedConfig.toggleVirtualKey == 123, "hexadecimal virtual key is parsed safely");
    Check(parsedConfig.defaultMode == DashboardMode::Manual, "MANUAL mode is parsed case-insensitively");
    Check(parsedConfig.contextSwitchDelay == std::chrono::milliseconds(2000),
        "context delay above the supported limit is clamped to 2000 milliseconds");
    Check(parsedConfig.hasInvalidValues, "out-of-range delay is reported as invalid input");

    const std::wstring invalidConfigPath = dataDirectory + L"\\Invalid.ini";
    const std::string invalidConfigText =
        "[General]\r\n"
        "Enabled=maybe\r\n"
        "ToggleVirtualKey=-1\r\n"
        "DefaultMode=UNKNOWN\r\n"
        "ContextSwitchDelayMs=999999999999999999999999\r\n";
    Check(WriteTextFile(invalidConfigPath, invalidConfigText), "invalid-config fixture is written");
    Config recoveredConfig;
    Check(recoveredConfig.Load(invalidConfigPath), "invalid values do not prevent config loading");
    Check(recoveredConfig.enabled, "invalid boolean falls back to the safe enabled default");
    Check(recoveredConfig.toggleVirtualKey == 0x79, "invalid virtual key falls back to F10");
    Check(recoveredConfig.defaultMode == DashboardMode::Auto, "invalid mode falls back to AUTO");
    Check(recoveredConfig.contextSwitchDelay == std::chrono::milliseconds(150),
        "overflowing delay falls back to the default delay");
    Check(recoveredConfig.hasInvalidValues, "invalid config values are reported to the caller");

    Config inaccessibleConfig;
    Check(!inaccessibleConfig.Load(temporaryDirectory.Path() + L"\\Missing\\StreetStats.ini"),
        "config loading fails gracefully when its parent directory is missing");

    const std::wstring logPath = dataDirectory + L"\\StreetStats.log";
    const StreetStats::Logger logger(logPath);
    Check(logger.Write("Offline logging test started."), "logger creates a new log file");
    Check(logger.Write("Offline logging test completed."), "logger appends another entry");
    const std::string logContents = ReadTextFile(logPath);
    Check(logContents.find("Offline logging test started.") != std::string::npos,
        "log contains its first English entry");
    Check(logContents.find("Offline logging test completed.") != std::string::npos,
        "log contains its appended English entry");
    Check(std::count(logContents.begin(), logContents.end(), '\n') == 2,
        "each requested log write creates one line");

    const StreetStats::Logger inaccessibleLogger(
        temporaryDirectory.Path() + L"\\Missing\\StreetStats.log");
    Check(!inaccessibleLogger.Write("This entry must not be written."),
        "logger reports an unavailable parent directory without throwing");

    StreetStats::RunInitialization();
    const std::string initializationLog = ReadTextFile(logPath);
    Check(initializationLog.find("StreetStats plugin initialization started.") != std::string::npos,
        "application initialization writes its startup log entry");
    Check(initializationLog.find("StreetStats loaded. Game rendering and live game data are not connected.") !=
            std::string::npos,
        "application initialization logs its offline runtime boundary");
}

} // namespace

int main() {
    TestInputPressEdges();
    TestDashboardVisibilityAndDefaults();
    TestAutomaticContextPriority();
    TestTransitionsBetweenAllContexts();
    TestManualModeAndReturnToAuto();
    TestContextStabilizationAndNoFlicker();
    TestZeroAndNegativeContextDelays();
    TestSnapshotAvailabilityContract();
    TestPresentationModelsAndFormatting();
    TestPresentationFormattingIgnoresLocale();
    TestPresentationAvailabilityAndInvalidData();
    TestPresentationTracksControllerAndSyntheticScenarios();
    TestConfigurationAndLogging();

    if (failures != 0) {
        std::cerr << failures << " of " << checks << " checks failed.\n";
        return EXIT_FAILURE;
    }

    std::cout << "All " << checks << " StreetStats core checks passed.\n";
    return EXIT_SUCCESS;
}
