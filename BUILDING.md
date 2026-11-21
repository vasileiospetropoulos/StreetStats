# Building and Testing StreetStats

StreetStats targets Windows x64 and uses the Visual Studio C++ toolchain bundled with Visual Studio 2022.

From a VS Code terminal in the project directory, run:

```powershell
.\build.bat
```

The script configures and builds the plugin, runs all registered CTest tests with failure output enabled, and copies the x64 plugin artifact to `build\StreetStats.asi` after success. It creates a temporary drive mapping while CMake/NMake runs because this workspace path contains characters that NMake treats as directives. The mapping is removed when the script finishes.

The plugin output is `build\StreetStats.asi`. A successful build only validates compilation and offline tests; it does not establish game or loader compatibility.

The core test executable covers simulated key states, deterministic dashboard contexts and timing, all five presentation models, formatting and status handling, synthetic snapshot fixtures, configuration defaults and invalid-value handling, local data-directory creation, application initialization logging, and append-only logging. Config and log tests isolate `LOCALAPPDATA` to a temporary test directory and clean up the files they create. Synthetic telemetry fixtures are test-only and are never used by the application.

## Current runtime boundary

The ASI exports `InitializeASI` and starts a background initialization worker. Whether the active loader calls that export has not been verified. The worker reads configuration and writes diagnostics only; it does not call game functions. The current build does not draw an in-game dashboard, poll F10, or read game data. Do not treat a successful compile or core test run as proof of in-game compatibility.

Configuration and logs are written to `%LOCALAPPDATA%\StreetStats\`. The plugin does not write into the game installation directory. Invalid settings fall back to documented defaults; delay values above 2000 milliseconds are clamped and reported.

See [Game State Snapshot Contract](docs/GAME_STATE.md) and [Offline Dashboard Presentation Model](docs/PRESENTATION_MODEL.md) for the provider and renderer-facing view-model contracts.

