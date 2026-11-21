# Changelog

## Unreleased

- Added a renderer-independent dashboard presenter that creates header, navigation, section, row, theme-role, and all five tab view models from controller state and snapshots.
- Expanded snapshot fields and added shared per-value availability states: available, not available, invalid, and not implemented.
- Added deterministic number, coordinate, speed, money, boolean, and clock formatting with invalid-value suppression.
- Added explicitly synthetic test fixtures and offline presentation tests; they are not connected to the application.
- Documented the snapshot and presentation-model contracts. No GTA runtime integration or rendering was added.
- Added a typed `GameStateSnapshot` contract and a null provider that reports data as unavailable.
- Hardened configuration parsing with strict boolean/numeric validation, safe defaults, and reporting for invalid values.
- Added graceful debug-output fallbacks when local data-directory or log-file access fails.
- Expanded offline tests for input edges, all automatic dashboard-context transitions, manual mode, stabilization, snapshot availability, configuration, local paths, and logging.
- Clarified that GTA hooks, live data, rendering, and in-game input remain unimplemented and unverified.

## 0.1.0 - Initial foundation

- Added an x64 ASI build target and minimal `InitializeASI` entry point; active loader compatibility is unverified.
- Added configuration and diagnostic logging under `%LOCALAPPDATA%\StreetStats\`.
- Added dashboard visibility and AUTO/MANUAL state logic with deterministic context priority and stabilization.
- Added key-down edge detection and tests for the game-independent state core.
- Documented the missing local reference checkout and unverified game integration points.
