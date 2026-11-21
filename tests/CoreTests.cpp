#include "config/Config.h"
#include "core/DashboardController.h"
#include "game/GameStateSnapshot.h"
#include "input/InputManager.h"
#include "logging/Logger.h"
#include "platform/LocalPaths.h"
#include "plugin/Application.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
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
    Check(!player.health.has_value(), "unprovided player health remains explicitly unavailable");
    Check(!player.isInVehicle.has_value(), "unprovided vehicle context remains explicitly unavailable");

    StreetStats::NullGameStateProvider provider;
    const auto providedSnapshot = provider.GetSnapshot();
    Check(providedSnapshot.status == StreetStats::SnapshotStatus::Unavailable,
        "null provider returns an unavailable snapshot");
    Check(!providedSnapshot.IsValid(), "null provider never claims valid game state");

    StreetStats::GameStateSnapshot invalidSnapshot;
    invalidSnapshot.status = StreetStats::SnapshotStatus::Invalid;
    Check(!invalidSnapshot.IsValid(), "invalid snapshot is rejected by the validity accessor");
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
    TestConfigurationAndLogging();

    if (failures != 0) {
        std::cerr << failures << " of " << checks << " checks failed.\n";
        return EXIT_FAILURE;
    }

    std::cout << "All " << checks << " StreetStats core checks passed.\n";
    return EXIT_SUCCESS;
}
