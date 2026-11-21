<p align="center">
  <img src="logo/StreetStats_Logo.png" alt="StreetStats official logo" width="760">
</p>

<h1 align="center">StreetStats</h1>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white" alt="C++20">
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-0078D4?logo=windows&logoColor=white" alt="Windows x64">
  <img src="https://img.shields.io/badge/Build-CMake-064F8C?logo=cmake&logoColor=white" alt="CMake">
  <img src="https://img.shields.io/badge/Stage-Offline%20Foundation-6A5ACD" alt="Offline foundation">
</p>

<p align="center"><strong>An independent dashboard project for Grand Theft Auto: San Andreas - The Definitive Edition.</strong></p>
<p align="center">The current release is an offline C++ foundation. It does not yet connect to the game.</p>

## Project Overview

StreetStats is being developed as a compact, context-aware dashboard for GTA San Andreas: The Definitive Edition. The repository currently provides the state-management, configuration, logging, and build foundations needed before runtime integration.

The game is not currently installed for compatibility testing. The project does not read GTA memory, install game hooks, handle in-game keyboard input, or draw a HUD. A successful build means only that the offline code compiled and its tests passed.

Read the [snapshot contract](docs/GAME_STATE.md), [technical reconnaissance](docs/TECHNICAL_RECONNAISSANCE.md), [build guide](BUILDING.md), and [changelog](CHANGELOG.md) for implementation details and project history.

## Features

| Capability | Current status | Details |
|---|---|---|
| x64 ASI build target | Implemented | CMake builds `StreetStats.asi` for Windows x64. |
| Configuration and logging | Implemented | Local settings and append-only diagnostics use `%LOCALAPPDATA%\StreetStats\`. |
| Dashboard state | Implemented offline | Tracks visibility, selected tab, AUTO/MANUAL mode, and stabilized context changes. |
| Input edge detection | Implemented offline | Detects a simulated press edge; it is not connected to Windows or GTA input. |
| Game-state contract | Implemented offline | Optional state fields and a null provider represent unavailable, valid, or invalid snapshots. |
| Offline automated tests | Implemented | CTest runs the core and Windows file/configuration tests. |
| In-game HUD, F10 handling, rendering hooks, live telemetry | Not implemented | These require separate source and runtime verification. |

## Architecture

The current components have narrow responsibilities:

| Component | Responsibility | Runtime connection |
|---|---|---|
| `plugin/Entry.cpp` | Exports `InitializeASI` and starts a worker thread. | Whether an installed loader invokes the export is unverified. |
| `plugin/Application.cpp` | Loads local configuration and writes initialization diagnostics. | Does not call game functions. |
| `core/DashboardController` | Owns dashboard visibility, mode, tab selection, and AUTO stabilization. | Receives a small caller-supplied context; no live game data is connected. |
| `input/InputManager` | Turns a Boolean key state into a one-time press edge. | Driven only by simulated states in tests. |
| `game/GameStateSnapshot` | Defines optional player, vehicle, weapon, world, and performance values. | `NullGameStateProvider` returns unavailable data; no game reader exists. |

The intended future flow is a validated provider producing snapshots for dashboard logic. The present project stops before that provider or any rendering/input callback. See [the snapshot contract](docs/GAME_STATE.md).

## Dashboard Design

The state model defines five tabs:

| Tab | Intended information |
|---|---|
| PLAYER | Player information |
| VEHICLE | Vehicle information |
| WEAPON | Weapon information |
| WORLD | World and location information |
| PERFORMANCE | Performance information |

These are state-model categories, not visible in-game screens. No HUD has been implemented.

In **AUTO** mode, a valid context selects a tab in this order:

1. VEHICLE when the player is in a vehicle.
2. WEAPON when the player is on foot with an active weapon.
3. WORLD when the player is on foot, unarmed, and indoors.
4. PLAYER for other supported contexts.

Context changes use a configurable stabilization delay to reduce tab flicker. **MANUAL** mode keeps the selected tab until the user or a future UI changes it. Both behaviors are tested with deterministic offline states; neither is connected to game data yet.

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
| `src/game/` | Optional game-state snapshot and provider interface |
| `src/config/` | Local INI settings and input validation |
| `src/logging/` | Timestamped append-only diagnostics |
| `src/platform/` | `%LOCALAPPDATA%` path handling |
| `tests/` | Offline state, configuration, path, and logging checks |
| `docs/` | Snapshot contract and technical reconnaissance |
| `logo/` | Project logo |
| `CMakeLists.txt`, `build.bat` | Build and test configuration |

## Requirements

To build the current offline foundation:

- Windows x64.
- Visual Studio 2022 with the x64 C++ tools.
- CMake 3.24 or newer, available through the Visual Studio installation used by `build.bat`.

GTA San Andreas: The Definitive Edition is not needed to compile or run the offline tests. It is needed for future compatibility inspection and runtime testing, and is not currently installed for that purpose.

## Building from Source

From a VS Code terminal in the project directory, run:

```powershell
.\build.bat
```

The script configures and builds the x64 target, runs CTest, and copies the plugin artifact to `build\StreetStats.asi` after success. It uses a temporary drive mapping to accommodate the workspace path with NMake and removes that mapping when finished.

See [BUILDING.md](BUILDING.md) for details and the runtime boundary.

## Testing

The build script runs the registered CTest suite with failure output enabled. The tests cover simulated key presses, dashboard priorities and transitions, manual mode, stabilization, snapshot availability, configuration defaults and invalid values, local data-directory creation, and logging.

The latest local run passed **1/1 CTest tests**; the test executable reported **109 successful checks**. These are offline checks only and do not verify loader compatibility or in-game behavior.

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

A missing INI file is created with these defaults. The log file is created on the first successful write. Invalid Boolean, key, or mode values fall back to defaults; unparsable delay values fall back to 150 ms. Invalid values are reported in the log. Logging is append-only and currently occurs during initialization, not every frame.

## Development Roadmap

1. **Offline foundation (current):** harden and test state, input-edge, configuration, logging, and snapshot contracts.
2. **Snapshot-driven presentation model:** define offline presentation behavior for unavailable, invalid, and partial snapshots without adding a renderer.
3. **Game compatibility research:** once GTA DE is available, inspect the executable and loader before selecting any runtime integration route.
4. **Runtime integration:** only after compatibility is established, consider validated game-state access, input handling, and drawing in separate, testable layers.

Milestone 1 is not complete. The roadmap does not imply that any future hook or renderer has been verified.

## Current Limitations

- GTA DE is not installed for runtime compatibility testing.
- No in-game HUD or dashboard rendering exists.
- F10 is only represented by a configuration default and an offline edge detector; it is not connected to actual keyboard input.
- There is no live GTA state provider or telemetry reader.
- No game hook, callback, or rendering framework has been selected or integrated.
- The ASI loader expected by the entry point has not been verified against an installed loader.

## Compatibility

The build target is Windows x64. That describes the compiled plugin architecture, not a verified compatible GTA build. The executable, loader behavior, ASI loading, and runtime behavior remain unverified.

StreetStats does not depend on SA:COOP. The local SA:COOP DE checkout is research material only and is excluded from the CMake build.

## Disclaimer

StreetStats is an independent, unofficial project. It is not affiliated with, endorsed by, or sponsored by Rockstar Games or Take-Two Interactive. Grand Theft Auto and related names and marks belong to their respective owners. This repository does not distribute GTA game files or assets.
