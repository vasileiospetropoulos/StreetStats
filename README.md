
<p align="center">
  <img src="logo/StreetStats_Logo.png" alt="StreetStats official logo" width="760">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white" alt="C++20">
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-0078D4?logo=windows&logoColor=white" alt="Windows x64">
  <a href="https://store.steampowered.com/app/1547000/Grand_Theft_Auto_San_Andreas_The_Definitive_Edition/">
    <img src="https://img.shields.io/badge/Steam-Initial%20Target-171A21?logo=steam&logoColor=white" alt="Steam Initial Target">
  </a>
  <img src="https://img.shields.io/badge/Epic%20Games-Planned-2F2D2E?logo=epicgames&logoColor=white" alt="Epic Games Planned">
  <img src="https://img.shields.io/badge/Rockstar%20Games-Planned-F0C419?logo=rockstargames&logoColor=black" alt="Rockstar Games Planned">
  <img src="https://img.shields.io/badge/Build-CMake-064F8C?logo=cmake&logoColor=white" alt="CMake">
  <img src="https://img.shields.io/badge/Stage-Offline%20Foundation-6A5ACD" alt="Offline foundation">
</p>

<p align="center"><strong>An independent dashboard project for <a href="https://store.steampowered.com/app/1547000/Grand_Theft_Auto_San_Andreas_The_Definitive_Edition/">Grand Theft Auto: San Andreas - The Definitive Edition</a>.</strong></p>

<p align="center">An offline C++20 foundation with a renderer-independent dashboard presentation model.</p>

---

## Project Overview

StreetStats is being developed as a compact, context-aware dashboard for GTA San Andreas: The Definitive Edition. The repository provides an offline presentation layer that transforms dashboard state and typed game-state snapshots into display-ready headers, navigation, sections, and rows.

The GTA executable has been identified and inspected. The complete 410-row signature audit is finished, with two StreetStats-relevant hook candidates identified. Ultimate ASI Loader v10.0.5 source and release payload have been inspected statically, but runtime loader compatibility and integration remain unverified; Milestone 1D is still open.

The project does not currently read live GTA memory, install game hooks, handle in-game keyboard input, or draw a HUD. A successful build means only that the offline code compiled and its tests passed.

Read the [snapshot contract](docs/GAME_STATE.md), [presentation model guide](docs/PRESENTATION_MODEL.md), [technical reconnaissance](docs/TECHNICAL_RECONNAISSANCE.md), [build guide](BUILDING.md), and [changelog](CHANGELOG.md) for implementation details and project history.

## Features

| Capability | Current status | Details |
|---|---|---|
| x64 ASI build target | Implemented | CMake builds `StreetStats.asi` for Windows x64. |
| Configuration and logging | Implemented | Local settings and append-only diagnostics use `%LOCALAPPDATA%\StreetStats\`. |
| Dashboard state | Implemented offline | Tracks visibility, selected tab, AUTO/MANUAL mode, and stabilized context changes. |
| Input edge detection | Implemented offline | Detects a simulated press edge; it is not connected to Windows or GTA input. |
| Game-state contract | Implemented offline | Typed fields and shared per-field statuses distinguish available, unavailable, invalid, and unimplemented values. |
| Dashboard presentation model | Implemented offline | Builds header, navigation, sections, rows, and all five tab models without a renderer. |
| Offline automated tests | Implemented | CTest runs the core and Windows file/configuration tests. |
| In-game HUD, F10 handling, rendering hooks, live telemetry | Not implemented | These require separate source and runtime verification. |

## Architecture

The current components have narrow responsibilities:

| Component | Responsibility | Runtime connection |
|---|---|---|
| `plugin/Entry.cpp` | Exports `InitializeASI` and starts a worker thread. | Whether an installed loader invokes the export is unverified. |
| `plugin/Application.cpp` | Loads local configuration and writes initialization diagnostics. | Does not call game functions. |
| `core/DashboardController` | Owns dashboard visibility, mode, tab selection, and AUTO stabilization. | Receives a caller-supplied context; no live game data is connected. |
| `input/InputManager` | Turns a Boolean key state into a one-time press edge. | Driven only by simulated states in tests. |
| `game/GameStateSnapshot` | Defines typed player, vehicle, weapon, world, and performance values with per-field status. | `NullGameStateProvider` returns unavailable data; no game reader exists. |
| `presentation/DashboardPresenter` | Combines controller state and a snapshot into all five display-ready tab models. | Not connected to the plugin application or a renderer. |

The future renderer is intended to consume only `DashboardViewModel`. The presenter does not access controller internals beyond its public read methods, call game APIs, or draw UI.

See the [snapshot contract](docs/GAME_STATE.md) and [presentation model guide](docs/PRESENTATION_MODEL.md).

## Dashboard Design

The state model defines five tabs:

| Tab | Intended information |
|---|---|
| PLAYER | State, model ID, health, armor, money, position, heading, zone, interior, and wanted level |
| VEHICLE | Name, model ID, speed, health, position, heading, engine, type, and occupant role |
| WEAPON | Name, ID, slot, ammunition, and weapon state |
| WORLD | Area, zone, interior/exterior, time, weather, and wanted level |
| PERFORMANCE | Current/average/minimum/maximum FPS, frame time, plugin and diagnostic status |

The offline presenter generates an ordered view model for every tab, including section and row labels. These remain presentation data, not visible in-game screens; no HUD has been implemented.

In **AUTO** mode, a valid context selects a tab in this order:

1. VEHICLE when the player is in a vehicle.
2. WEAPON when the player is on foot with an active weapon.
3. WORLD when the player is on foot, unarmed, and indoors.
4. PLAYER for other supported contexts.

Context changes use a configurable stabilization delay to reduce tab flicker. **MANUAL** mode keeps the selected tab until the user or a future UI changes it. Both behaviors are tested with deterministic offline states; neither is connected to game data yet.

Available values are formatted deterministically; missing, invalid, and unimplemented values retain explicit status labels instead of being shown as numeric placeholders. Coordinates use two decimals, money uses comma grouping, speed displays in km/h, and time uses `HH:MM`.

The model exposes semantic charcoal, olive, khaki, beige, and off-white theme roles and reserves a compact branding area; it does not load the logo or implement layout drawing.

## Technology Stack

- C++20.
- Windows x64 target and Windows APIs for configuration, local paths, and logging.
- CMake project generation and the Visual Studio 2022 C++ toolchain.
- CTest for the offline automated test executable.
- No third-party C++ libraries are currently required by the project.

## Project Structure

| Path | Purpose |
|---|---|
| `src/plugin/` | ASI entry point and initialization worker |
| `src/core/` | Dashboard state controller |
| `src/input/` | Game-independent press-edge state |
| `src/game/` | Typed game-state snapshot and provider interface |
| `src/presentation/` | Renderer-independent dashboard view models and formatting |
| `src/config/` | Local INI settings and input validation |
| `src/logging/` | Timestamped append-only diagnostics |
| `src/platform/` | `%LOCALAPPDATA%` path handling |
| `tests/fixtures/` | Explicitly synthetic snapshots for tests only |
| `tests/` | Offline controller, presentation, configuration, path, and logging checks |
| `docs/` | Snapshot, presentation, and technical reconnaissance guides |
| `logo/` | Official StreetStats project logo |
| `CMakeLists.txt`, `build.bat` | Build and test configuration |

## Requirements

To build the current offline foundation:

- Windows x64.
- Visual Studio 2022 with the x64 C++ tools.
- CMake 3.24 or newer, available through the Visual Studio installation used by `build.bat`.

GTA San Andreas: The Definitive Edition is installed and its Steam executable has been inspected. The identified executable is version `1.0.113.49697469`. The loader's source and pinned release payload have been statically inspected, but runtime loader compatibility has not been verified.

The GTA game is not required to compile or run the current offline tests.

## Building from Source

From a VS Code terminal in the project directory, run:

```powershell
.\build.bat
```

The script configures and builds the x64 target, runs CTest, and copies the plugin artifact to `build\StreetStats.asi` after success. It uses a temporary drive mapping to accommodate the workspace path with NMake and removes that mapping when finished.

See [BUILDING.md](BUILDING.md) for details and the runtime boundary.

## Testing

The build script runs the registered CTest suite with failure output enabled. The tests cover simulated key presses, dashboard priorities and transitions, manual mode, stabilization, snapshot availability, configuration defaults and invalid values, local data-directory creation, and logging.

The latest local run passed **1/1 CTest tests**; the test executable reported **319 successful checks**. These include presentation formatting, locale independence, all tab models, partial/unavailable/invalid data, and synthetic test scenarios. They do not verify loader compatibility or in-game behavior.

## Configuration and Logging

On initialization, the plugin creates or uses:

```text
%LOCALAPPDATA%\StreetStats\StreetStats.ini
%LOCALAPPDATA%\StreetStats\StreetStats.log
```

The generated configuration uses English keys and these defaults:

| Setting | Default | Behavior |
|---|---:|---|
| `General.Enabled` | `1` | Allows initialization to continue past config loading; no dashboard feature is currently connected. |
| `General.ToggleVirtualKey` | `121` | F10 virtual-key value; not currently polled or connected. |
| `General.DefaultMode` | `AUTO` | Parsed default dashboard mode; not yet wired to a runtime controller. |
| `General.ContextSwitchDelayMs` | `150` | Parsed AUTO stabilization delay; not yet wired to a runtime controller. Values above 2000 are clamped. |

A missing INI file is created with these defaults. The log file is created on the first successful write. Invalid Boolean, key, or mode values fall back to defaults; unparsable delay values fall back to 150 ms. Invalid values are reported in the log.

Logging is append-only and currently occurs during initialization, not every frame.

## Development Roadmap

1. **Offline foundation — Completed:** State, input-edge, configuration, logging, snapshot, and presentation models are covered by automated tests.

2. **Milestone 1C — Partially completed:** The installed Steam executable has been identified. The complete 410-row signature audit found two StreetStats-relevant hook candidates; neither has been installed as a hook or runtime-validated.

3. **Milestone 1D — Preflight and diagnostic loader validation:** The full signature audit and pinned v10.0.5 static loader review are complete. Runtime loader compatibility remains unverified, so Milestone 1D remains open pending human review before any runtime experiment.

4. **Runtime integration:** After compatibility is established, implement validated game-state access, actual keyboard input, and dashboard rendering in separate, testable layers.

5. **Live game data:** Connect the PLAYER, VEHICLE, WEAPON, WORLD, and PERFORMANCE tabs to verified game information.

6. **Final release:** Complete in-game testing, compatibility checks, documentation, screenshots, and release preparation.

Milestone 1 is not complete. No game hook, renderer, or live game-state reader has been verified.

## Current Limitations

- The complete 410-row GTA Steam executable signature audit is finished and identified two StreetStats-relevant hook candidates; runtime hook validity remains unverified.
- ReShade 4.9.1.1003 was identified in the game directory. Its `dxgi.dll` installation has not been modified.
- Ultimate ASI Loader v10.0.5 has been statically inspected; its payload and source support a `version.dll` proxy alias, but the loader has not been installed or runtime-tested.
- No in-game HUD or dashboard rendering exists.
- F10 is only represented by a configuration default and an offline edge detector; it is not connected to actual keyboard input.
- There is no live GTA state provider or telemetry reader.
- No game hook, callback, or rendering framework has been installed or runtime-verified.
- The `InitializeASI` loading behavior remains unverified against the actual installed loader.

## Compatibility

StreetStats is designed to be independent of any particular game launcher. Its initial development and compatibility target is the Steam PC version.

| Launcher | Status | Notes |
|---|---|---|
| Steam | Initial target | Executable identified; runtime loading and compatibility testing remain pending. |
| Epic Games Store | Planned | Not yet inspected or tested. |
| Rockstar Games Launcher | Planned | Not yet inspected or tested. |

The current build target is Windows x64. This describes the compiled plugin architecture, not a guarantee of compatibility with every GTA distribution or executable version.

StreetStats does not depend on SA:COOP. The local SA:COOP DE checkout is research material only and is excluded from the CMake build.

## License

StreetStats is released under the [MIT License](LICENSE).

See the [LICENSE](LICENSE) file for the complete license terms.

## Disclaimer

StreetStats is an independent, unofficial project. It is not affiliated with, endorsed by, or sponsored by Rockstar Games or Take-Two Interactive.

Grand Theft Auto and related names and marks belong to their respective owners. This repository does not distribute GTA game files or assets.
