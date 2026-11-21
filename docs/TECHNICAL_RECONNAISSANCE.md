# StreetStats Technical Reconnaissance

Status: Phase 2 source inspection complete; installed game and loader verification blocked by the missing active Win64 path.
Updated: 2026-11-21.

## Scope and evidence labels

This report continues the Phase 1 notes. The newly supplied `reference/sa-coop-de-main/` checkout was inspected as source material only. It remains a reference implementation and is not a StreetStats dependency. No game, loader, or SA:COOP files were changed. No dashboard or game hook was implemented.

"Reference-source confirmed" means the checked-in code demonstrates the behavior, not that the same behavior was verified in the user's active game. "Candidate" means the approach is technically promising but still depends on validation against the exact installed executable and runtime.

## Phase 2 status

| Item | Finding |
|---|---|
| SA:COOP DE source | Local checkout identifies itself as v0.2.2-de in `CHANGELOG.md`; relevant source and address maps were inspected. |
| Game executable | Not identified. The brief still contains the literal placeholder `[PASTE THE ACTUAL GAME Win64 DIRECTORY HERE]`. |
| Steam candidate folder | The registered Steam root is `C:\Program Files (x86)\Steam`. Its named GTA DE Win64 folder exists but is incomplete: no game executable, Steam app manifest, `version.dll`, `coop.asi`, or `coop` directory was found there. |
| Installed ASI loader | Not identified. There is no `version.dll` in the inspected candidate folder, so its exports, plugin policy, configuration, and debug log cannot be checked. |
| Game-specific signature check | Not run. There is no target executable, and the reference verifier writes into the reference checkout. |
| In-game behavior | Not tested. No claim of in-game compatibility is made. |

The discovered directory is not enough to establish that it is the active Steam installation. The game executable's path, size, version, PE architecture, PE metadata, SHA-256, and Steam build therefore remain unknown.

## Reference source findings

### Files inspected

- `reference/sa-coop-de-main/README.md`
- `reference/sa-coop-de-main/CHANGELOG.md`
- `reference/sa-coop-de-main/src/client/app/entry/dllmain.cpp`
- `reference/sa-coop-de-main/src/client/app/core/Core.cpp`
- `reference/sa-coop-de-main/src/client/shared/ui/input/Input.h`
- `reference/sa-coop-de-main/src/client/shared/ui/input/Input.cpp`
- `reference/sa-coop-de-main/src/client/shared/ui/renderer/Renderer.h`
- `reference/sa-coop-de-main/src/client/shared/ui/renderer/Renderer.cpp`
- `reference/sa-coop-de-main/src/client/shared/game/de/Addr.h`
- `reference/sa-coop-de-main/src/client/shared/game/de/Addr.cpp`
- `reference/sa-coop-de-main/src/client/shared/game/Game.h` and relevant player/vehicle readers
- `reference/sa-coop-de-main/tools/de_sigcheck.py`
- `reference/sa-coop-de-main/tools/build.py`
- Relevant `docs/de/map_*.tsv` files: `map_core.tsv`, `map_game.tsv`, `map_ui.tsv`, `map_uiwidgets.tsv`, `map_players.tsv`, `map_vehicles.tsv`, and `map_worlda.tsv`
- Existing `reference/sa-coop-de-main/docs/de/sigcheck.txt` and the UI/input probe sources

The checkout changelog names version v0.2.2-de. The README describes the Windows install location as `Gameface/Binaries/Win64`, with an x64 ASI loader named `version.dll`, plus `coop.asi` and a `coop` directory. That is reference install documentation, not evidence about the current game folder.

### Initialization sequence

In `src/client/app/entry/dllmain.cpp:11-16`, process attach calls `DisableThreadLibraryCalls` and then `coop::core::Init(hinst)` directly from `DllMain`. On process detach it calls the shutdown logger.

In `src/client/app/core/Core.cpp:383-485`, `Init` creates/loads configuration and logging, installs diagnostics, logs the executable path and size, resolves game addresses, checks a set of required symbols, initializes MinHook, applies patches, installs hooks, and initializes module callbacks. If required addresses are absent, it logs unsupported-game status and returns. Auto-connect is deferred to the first frame because the network stack is not ready inside `DllMain`.

This sequence performs file I/O, address scanning, and hook setup from the `DllMain` call path. It is reference behavior, not a lifecycle StreetStats should copy. StreetStats currently exports `InitializeASI` and creates a worker thread from it (`src/plugin/Entry.cpp:12-32`); whether the installed loader calls this export, and under what settings, is unknown until that loader is inspected.

### Game-thread and rendering callbacks

- `Core.cpp:72-97` defines `HookGameProcess` around `CGame::Process`, identified in the source comment as the game-world tick on the game thread. It advances the frame, runs shared per-frame work, calls the original process function, and dispatches module pre/post work.
- `Core.cpp:99-129` defines `HookRender2d` around `Render2dStuff`. It calls the original 2D renderer first, then performs the shared frame fallback if necessary, opens the renderer, updates mouse state, calls module render functions, draws SA:COOP UI, and closes the renderer/input frame.
- `Core.cpp:145-195` contains the shared frame work. The render and process hooks coordinate it so it runs once for a frame. The first usable frame installs input after a game window is available.

These are source-confirmed SA:COOP callback roles. They are candidates for StreetStats only: their addresses and hook behavior have not been checked against the installed executable, and SA:COOP or other mods may already hook the same functions.

### 2D rendering

`shared/ui/renderer/Renderer.h` describes an immediate-mode 2D renderer using the game's HUD path, on the game thread after the original HUD work. In `Renderer.cpp:94-109`, `Renderer::Begin` gates rendering on resolved symbols and valid virtual-screen dimensions. `Rect` uses the game's sprite quad helpers, including `CSprite2d_FillRectVertices` and `CSprite2d_SubmitQuad` (`Renderer.cpp:111-122`). `Print` uses the game's `CFont` state and `CFont_RenderFontBuffer`, restoring font state afterward (`Renderer.cpp:133-168`).

This native HUD route is the strongest rendering candidate in the reference because it avoids introducing a separate swap-chain renderer. It is not yet safe to call: the required signatures, calling conventions, state assumptions, and render timing must first be confirmed on the actual Steam executable.

### Input and F10

`shared/ui/input/Input.cpp:60-70` subclasses the game's window procedure with `SetWindowLongPtrW(GWLP_WNDPROC)` and also hooks cursor functions. `CoopWndProc` routes messages to the input handler and forwards unconsumed messages. `OnMessage` handles `WM_KEYDOWN`/`WM_SYSKEYDOWN` and derives the repeat flag from bit 30 of `lParam` (`Input.cpp:136-147`); `Core::OnKeyDown` ignores repeat presses for one-shot actions (`Core.cpp:332-380`). Keyboard messages are swallowed only while an SA:COOP UI surface captures keyboard input; held keys are released when capture opens.

The reference's default config lists T, G, and F2 bindings (`shared/config/Config.h:43-46`); the default handler also uses F9, U, and F7. No default F10 action was found. The SA:COOP F9 key page can accept bindings, so an F10 conflict cannot be ruled out without the active `coop.ini` and user's selected bindings.

For StreetStats, the candidate is to enqueue a single F10 toggle on the first key-down edge, ignore autorepeat, and process the state change on the game thread. Do not consume the key unless the dashboard is actively taking keyboard input. The actual window procedure, capture rules, focused-window behavior, and coexistence with the loader/mod hooks still need runtime validation.

### Address resolution and compatibility checks

`shared/game/de/Addr.h:25-28` exposes resolved address storage and `Has(Id)` gates. `Addr.cpp:154-192` resolves symbols from the main executable using the address maps and signatures: it checks hinted locations, scans executable sections when needed, and has a disk-image fallback for cases where an in-memory prologue was changed by another hook. The core checks required symbol IDs before proceeding (`Core.cpp:412-436`). Maps are source data for generated address tables; entries are not proof that an address is valid in another executable.

The resolver is a useful design reference, not a drop-in safety guarantee. Any StreetStats resolver needs explicit PE image bounds/readability checks, unique-match enforcement, symbol-level capability gates, expected-instruction validation, and a fail-closed path. A signature match alone does not validate a function's ABI or the surrounding data layout.

`tools/de_sigcheck.py` assumes three neighboring files named `SanAndreas_current.exe`, `SanAndreas_Day1_edition.exe`, and `SanAndreas_steam.exe` (`de_sigcheck.py:21-23`). For the current build it requires one unique signature at the expected current RVA and performs additional checks by row kind, such as `.pdata` function-boundary, global-reference, and callsite checks. If a Steam image is loaded, the script checks that each signature is unique in that image and prints its found address; it does not compare that Steam address against a Steam-specific expected RVA. Rows with signature `-` are skipped.

The script writes `docs/de/sigcheck.txt` inside the reference tree (`de_sigcheck.py:108-125`). It was not run: the target image is unavailable and running it as-is would overwrite a checked-in reference artifact. The existing report's timestamp is 2026-11-16 and states 410/410 pass, 51 skipped. That report does not identify or hash the executable inputs, so it is not verification of the user's current Steam binary.

`tools/build.py` documents the reference project's llvm-mingw/Python build flow and its `--arch x64` client build. The build script was inspected, not run. The reference's generated output and dependencies are not part of StreetStats.

### Player and vehicle data

`shared/game/Game.h:191-200` wraps entity position and heading. Ped health, armor, active-weapon, in-vehicle, and vehicle-pointer accessors are around `Game.h:266-284`; vehicle health and engine state are around `Game.h:317-331`; `FindPlayerPed(0)` is resolved at `Game.h:434`. Reference readers in `entities/player/Players.cpp:1351-1364` and `entities/vehicle/VehicleState.cpp:121-128` show how state is gathered after readiness checks.

Those wrappers include build-specific field offsets and assumptions. They must not be copied as verified StreetStats offsets. A separate reader must check game readiness and pointer validity, and all units/semantics (including speed) must be derived and verified before exposing values to the dashboard. The source's use of velocity scaling is not enough to label it as a dashboard speed unit.

## Inspection of the discovered Steam candidate

The Steam registry points to `C:\Program Files (x86)\Steam`. The named game directory exists at:

`C:\Program Files (x86)\Steam\steamapps\common\GTA San Andreas - The Definitive Edition\Gameface\Binaries\Win64`

This directory contains ReShade files (`dxgi.dll`, `dxgi.log`, and ReShade INI files), but no executable was found in the candidate game tree. No Steam `appmanifest_1547000.acf` was found at the registered library location.

The inspected `dxgi.dll` is ReShade, not an ASI loader: file description is "crosire's ReShade post-processing injector for 64-bit", product version 4.9.1.1003, size 3,671,312 bytes, and SHA-256 `7520CB9170FCA0F01F643C5FE5661F39421EA8D120A1E8FD2E8A387DB6E7D3CC`. A ReShade log in that folder records a prior load from `dxgi.dll` into a `SanAndreas.exe` path on this machine; it is historical log evidence, not proof that the executable or install is currently present. No game PE metadata or game executable hash can be reported.

Because `version.dll` is absent from this candidate, Ultimate ASI Loader identity exports, ASI discovery/loading behavior, `global.ini`/loader settings, loader debug logs, and `InitializeASI` invocation cannot be verified. The presence of a ReShade proxy does not establish loader coexistence or the game's active renderer setup.

## Current StreetStats boundary

- `src/plugin/Entry.cpp` exports `InitializeASI`, guards against repeated initialization, and starts a worker thread.
- `src/plugin/Application.cpp` loads local config and logging only; it does not inspect the game or install hooks.
- `src/input/InputManager.cpp` detects a pure key-down edge; it is not connected to Windows messages.
- `src/core/DashboardController.cpp` manages dashboard visibility, selected tab, mode, and context switching from supplied snapshots; it receives no live game data.
- No StreetStats game-state reader, renderer, or game hook is present.

The current modular boundary is suitable to preserve: keep the dashboard controller independent of engine reads, and add a separate integration layer that supplies validated snapshots.

## Recommended StreetStats integration

1. Obtain the exact active Win64 directory. Inspect the actual executable and record its path, size, version resources, PE machine/subsystem/sections, SHA-256, and Steam build evidence. Do not copy it into the repository.
2. Inspect the active `version.dll`, loader-identification exports, adjacent loader configuration/logs, and actual SA:COOP files/config. Confirm whether the loader calls `InitializeASI` and whether that call is outside loader lock.
3. Adapt the address verification into a read-only invocation against that exact executable, with all output directed to a StreetStats-owned report or temporary path. Compare Steam hits with Steam-specific expected addresses where available; add instruction/layout validation for any candidate symbol. Do not run the reference script unmodified.
4. Add an integration boundary such as `IGameStateReader` and an immutable `GameStateSnapshot`. Implement only after the executable/build and required signatures are validated. Read game objects on the game thread after a readiness check; publish the snapshot for rendering rather than following live game pointers inside UI drawing code.
5. Prototype a single validated game-thread callback, then a post-HUD 2D callback. Prefer the game's own font/quad routines if the required symbols and render lifecycle are confirmed. Keep each feature disabled when its capability checks fail.
6. Add F10 as a non-repeating edge event through the confirmed game window input path. Verify forwarding, capture, focus, custom SA:COOP bindings, and hook coexistence in a controlled in-game run.
7. Only after the diagnostic hook, input edge, rendering, and a small set of live state values are verified should dashboard widgets consume the snapshots.

For updates, identify the executable build and hash, resolve only unique signatures inside validated executable sections, verify instruction shape/call convention and associated data layout, and fail closed on missing or ambiguous symbols. Keep per-symbol capability gates, log the build identity and resolution outcome, and re-check hook chaining when other ASI mods are present.

## Unresolved facts and risks

- Exact active game Win64 directory and executable filename.
- Executable size, file version, PE architecture/metadata, SHA-256, and Steam build.
- Installed ASI loader identity, export surface, loading policy, configuration, and debug log.
- Whether SA:COOP DE v0.2.2-de is installed in the active directory and its actual key config.
- Whether reference signatures and function/data layouts match the active Steam executable.
- Hook chaining and input/render behavior with the active loader, SA:COOP, ReShade, and other mods.
- Runtime meaning/units for each dashboard statistic and all UI behavior in the actual game.

Primary technical risks are calling an invalid function or reading a wrong layout after an update, deadlocking or destabilizing loader initialization, colliding with another hook, swallowing gameplay input, and drawing with game UI state at the wrong phase. No installed binary or runtime test is available to resolve these risks yet.

## Exact next implementation task

After the user supplies the active Win64 path, perform read-only executable and loader inspection, then run a path-directed signature check that leaves the reference checkout untouched. Use those results to select one verified diagnostic game-thread hook and one verified post-HUD draw hook. Do not implement the dashboard or mark Milestone 1 complete before that evidence exists.

## Milestone 1A offline foundation

The active task hardens only code that can be built and tested without GTA. It does not implement hooks, memory access, a renderer, game input, or an in-game HUD.

- `src/game/GameStateSnapshot.h` defines optional player, vehicle, weapon, world, and performance values with an overall `Unavailable`, `Valid`, or `Invalid` status. Empty optionals mean unavailable. `NullGameStateProvider` returns an unavailable snapshot and supplies no sample telemetry. See `docs/GAME_STATE.md` for the contract and units.
- `DashboardController` remains a game-independent state machine. Its caller supplies a known `GameStateContext`; unknown state must not be converted into false flags for automatic selection.
- `InputManager` remains a pure key-edge detector driven by simulated input in tests. No Windows key polling or window callback is connected.
- Configuration defaults are enabled, F10 virtual key 121, AUTO mode, and a 150 ms context delay. Invalid booleans, virtual keys, and modes fall back to defaults. Delays above 2000 ms are clamped; unparsable delays fall back to 150 ms. The config reports invalid values so initialization can log one warning.
- The config and log test uses a temporary `LOCALAPPDATA` override; it does not write into the user's actual profile. Logging remains explicit append-only calls during initialization and reports write failures through the debugger output.
- `build.bat` runs the CMake build and registered CTest suite before copying the plugin artifact. Passing offline tests does not verify the ASI loader or game integration.
- Offline validation on 2026-11-21 succeeded: `build.bat` built the x64 plugin, CTest passed 1/1 registered test, and the test executable reported 109 successful checks. The copied `build/StreetStats.asi` was 21,504 bytes. This is build/test evidence only, not game compatibility evidence.

The next suitable milestone is Milestone 1B: a snapshot-driven dashboard presentation model with tests for unavailable, invalid, and partial snapshots, still without GTA hooks or rendering. Actual game integration remains blocked until a GTA DE executable is available for inspection and controlled runtime validation.
