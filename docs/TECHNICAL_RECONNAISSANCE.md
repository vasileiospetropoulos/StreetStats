# StreetStats Technical Reconnaissance

Status: Milestone 1C read-only installation inspection and Milestone 1D pre-flight analysis are documented. The Steam target signature-cardinality audit and UAL binary inspection are complete; Milestone 1D remains open because the loader has not been installed or runtime-tested and its Authenticode chain is not trusted by this host.
Updated: 2026-11-21.

## Scope and evidence labels

This report continues the Phase 1 notes. The newly supplied `reference/sa-coop-de-main/` checkout was inspected as source material only. It remains a reference implementation and is not a StreetStats dependency. No game, loader, or SA:COOP files were changed. No dashboard or game hook was implemented.

"Reference-source confirmed" means the checked-in code demonstrates the behavior, not that the same behavior was verified in the user's active game. "Candidate" means the approach is technically promising but still depends on validation against the exact installed executable and runtime.

## Phase 2 inspection status (historical)

| Item | Finding |
|---|---|
| SA:COOP DE source | Local checkout identifies itself as v0.2.2-de in `CHANGELOG.md`; relevant source and address maps were inspected. |
| Game executable | Not identified during Phase 2. Its brief contained the literal placeholder `[PASTE THE ACTUAL GAME Win64 DIRECTORY HERE]`. The installation was verified later in Milestone 1C; see the current findings below. |
| Steam candidate folder | At the time of Phase 2, the registered Steam root was `C:\Program Files (x86)\Steam`; its named GTA DE Win64 folder had no game executable, Steam app manifest, `version.dll`, `coop.asi`, or `coop` directory. That old directory finding may not describe the current installation. |
| Installed ASI loader | Not identified in the Phase 2 candidate folder. Loader exports, plugin policy, configuration, and debug log were not established in that phase. |
| Game-specific signature check | Not run against a current target. The reference verifier also writes into the reference checkout. |
| In-game behavior | Not tested. No claim of in-game compatibility is made. |

The Phase 2 candidate directory was not enough to establish an active installation. Its negative findings describe that earlier inspection only and are superseded by the Milestone 1C inspection below.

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

This native HUD route is the strongest rendering candidate in the reference because it avoids introducing a separate swap-chain renderer. Milestone 1C later confirmed the `Render2dStuff` pattern location in the installed Steam executable, but that does not verify draw-helper signatures, calling conventions, state assumptions, render timing, or runtime safety.

### Input and F10

`shared/ui/input/Input.cpp:60-70` subclasses the game's window procedure with `SetWindowLongPtrW(GWLP_WNDPROC)` and also hooks cursor functions. `CoopWndProc` routes messages to the input handler and forwards unconsumed messages. `OnMessage` handles `WM_KEYDOWN`/`WM_SYSKEYDOWN` and derives the repeat flag from bit 30 of `lParam` (`Input.cpp:136-147`); `Core::OnKeyDown` ignores repeat presses for one-shot actions (`Core.cpp:332-380`). Keyboard messages are swallowed only while an SA:COOP UI surface captures keyboard input; held keys are released when capture opens.

The reference's default config lists T, G, and F2 bindings (`shared/config/Config.h:43-46`); the default handler also uses F9, U, and F7. No default F10 action was found. The SA:COOP F9 key page can accept bindings, so an F10 conflict cannot be ruled out without the active `coop.ini` and user's selected bindings.

For StreetStats, the candidate is to enqueue a single F10 toggle on the first key-down edge, ignore autorepeat, and process the state change on the game thread. Do not consume the key unless the dashboard is actively taking keyboard input. The actual window procedure, capture rules, focused-window behavior, and coexistence with the loader/mod hooks still need runtime validation.

### Address resolution and compatibility checks

`shared/game/de/Addr.h:25-28` exposes resolved address storage and `Has(Id)` gates. `Addr.cpp:154-192` resolves symbols from the main executable using the address maps and signatures: it checks hinted locations, scans executable sections when needed, and has a disk-image fallback for cases where an in-memory prologue was changed by another hook. The core checks required symbol IDs before proceeding (`Core.cpp:412-436`). Maps are source data for generated address tables; entries are not proof that an address is valid in another executable.

The resolver is a useful design reference, not a drop-in safety guarantee. Any StreetStats resolver needs explicit PE image bounds/readability checks, unique-match enforcement, symbol-level capability gates, expected-instruction validation, and a fail-closed path. A signature match alone does not validate a function's ABI or the surrounding data layout.

`tools/de_sigcheck.py` assumes three neighboring files named `SanAndreas_current.exe`, `SanAndreas_Day1_edition.exe`, and `SanAndreas_steam.exe` (`de_sigcheck.py:21-23`). For the current build it requires one unique signature at the expected current RVA and performs additional checks by row kind, such as `.pdata` function-boundary, global-reference, and callsite checks. If a Steam image is loaded, the script checks that each signature is unique in that image and prints its found address; it does not compare that Steam address against a Steam-specific expected RVA. Rows with signature `-` are skipped.

The script writes `docs/de/sigcheck.txt` inside the reference tree (`de_sigcheck.py:108-125`). It was not run during Phase 2: no target image was available, and running it as-is would overwrite a checked-in reference artifact. The existing report's timestamp is 2026-11-16 and states 410/410 pass, 51 skipped. That report does not identify or hash the executable inputs, so it is not verification of the user's current Steam binary. The later Milestone 1C path-directed checks are described below.

`tools/build.py` documents the reference project's llvm-mingw/Python build flow and its `--arch x64` client build. The build script was inspected, not run. The reference's generated output and dependencies are not part of StreetStats.

### Player and vehicle data

`shared/game/Game.h:191-200` wraps entity position and heading. Ped health, armor, active-weapon, in-vehicle, and vehicle-pointer accessors are around `Game.h:266-284`; vehicle health and engine state are around `Game.h:317-331`; `FindPlayerPed(0)` is resolved at `Game.h:434`. Reference readers in `entities/player/Players.cpp:1351-1364` and `entities/vehicle/VehicleState.cpp:121-128` show how state is gathered after readiness checks.

Those wrappers include build-specific field offsets and assumptions. They must not be copied as verified StreetStats offsets. A separate reader must check game readiness and pointer validity, and all units/semantics (including speed) must be derived and verified before exposing values to the dashboard. The source's use of velocity scaling is not enough to label it as a dashboard speed unit.

## Phase 2 Steam candidate folder (historical)

The Steam registry pointed to `C:\Program Files (x86)\Steam`. The named game directory was:

`C:\Program Files (x86)\Steam\steamapps\common\GTA San Andreas - The Definitive Edition\Gameface\Binaries\Win64`

At that time, the candidate directory contained ReShade files (`dxgi.dll`, `dxgi.log`, and ReShade INI files), but no executable was found in the candidate game tree and no Steam `appmanifest_1547000.acf` was found at the registered library location. This was a stale/incomplete installation view.

The inspected `dxgi.dll` was identified as ReShade: file description was "crosire's ReShade post-processing injector for 64-bit", product version 4.9.1.1003, size 3,671,312 bytes, and SHA-256 `7520CB9170FCA0F01F643C5FE5661F39421EA8D120A1E8FD2E8A387DB6E7D3CC`. That earlier log evidence did not identify the current executable. The current executable metadata is recorded below.

The earlier folder did not establish loader state, ASI discovery/loading behavior, `global.ini`/loader settings, or `InitializeASI` invocation. The current scoped loader inventory is recorded below.

## Current StreetStats boundary

- `src/plugin/Entry.cpp` exports `InitializeASI`, guards against repeated initialization, and starts a worker thread.
- `src/plugin/Application.cpp` loads local config and logging only; it does not inspect the game or install hooks.
- `src/input/InputManager.cpp` detects a pure key-down edge; it is not connected to Windows messages.
- `src/presentation/DashboardPresentation.cpp` creates all five renderer-independent tab models from controller state and a snapshot.
- `src/core/DashboardController.cpp` manages dashboard visibility, selected tab, mode, and context switching from a supplied `GameStateContext`; it receives no live game data.
- No StreetStats game-state reader, renderer, or game hook is present.

The offline presentation layer is also separate from game access. A future provider must supply validated snapshots; a future renderer should consume `DashboardViewModel` rather than inspecting snapshots directly.

## Milestone 1C: installed game compatibility reconnaissance

This milestone used read-only inspection. No game file, ReShade file, SA:COOP reference file, or executable was changed or run. The results below distinguish static evidence from untested integration hypotheses.

### Installed executable and adjacent binaries

The verified game directory is:

`C:\Program Files (x86)\Steam\steamapps\common\GTA San Andreas - The Definitive Edition\Gameface\Binaries\Win64`

| File | Verified metadata | SHA-256 | Authenticode |
|---|---|---|---|
| `SanAndreas.exe` | 89,497,064 bytes; version `1.0.113.49697469`; PE32+ AMD64/x64, Windows GUI | `63E633BB51C35FE35CA98F503B62E7DDB8403ABE4C9D501CFA9162892453846F` | Valid; Rockstar Games, Inc. |
| `dxgi.dll` | 3,671,312 bytes; version `4.9.1.1003`; product ReShade; x64 | `7520CB9170FCA0F01F643C5FE5661F39421EA8D120A1E8FD2E8A387DB6E7D3CC` | `UnknownError`; signer subject is ReShade, but the certificate chain is not trusted by this host |
| `MTLX.dll` | 633,832 bytes; no file/product version or company/product resource found; x64 | `A78D7F5FCE3623487411E9F5F8264543A0577148C13A8B7C00F9ECEE08F310AE` | Valid; Rockstar Games, Inc. |

Steam's `appmanifest_1547000.acf` identifies app `1547000`, the expected game name and install directory, and build ID `16391096`. The executable directly imports `dxgi.dll`, `WINMM.dll`, `VERSION.dll`, and `steam_api64.dll`; its VERSION API imports include `VerQueryValueA`, `GetFileVersionInfoW`, and `GetFileVersionInfoSizeW`.

### ReShade and loader inventory

The `dxgi.dll` version resources identify crosire's ReShade 4.9.1.1003. Its adjacent `dxgi.log` explicitly records that ReShade loaded this DLL into this `SanAndreas.exe` path. The log records hooks for `user32.dll`, D3D/DXGI components and other graphics/network APIs, and records registration of the `UnrealWindow` class. This is evidence of a previous ReShade initialization, not a StreetStats runtime test.

The DLL exports 426 named functions, including DXGI, D3D, OpenGL, Vulkan and Winsock-facing exports; no `InitializeASI` or obvious ASI-loader export was found. The file resources and log identify it as ReShade. Static export inspection alone cannot conclusively rule out additional embedded/chained loader behavior, so combined-proxy behavior remains unresolved. There is no evidence that this `dxgi.dll` is Ultimate ASI Loader.

A scoped recursive scan of `Gameface\Binaries` found no `.asi`, `version.dll`, `dinput8.dll`, `winmm.dll`, `vorbisFile.dll`, or loader configuration/log file. The only matching proxy candidate found was the known ReShade `dxgi.dll`; no plugin directory was found in that tree. The game has no local `version.dll`, so its imported VERSION APIs currently resolve without a local proxy in this directory.

The available `sa-coop-de-main.zip` is a source archive and contains no `.dll`, `.asi`, or `.exe` release binaries. SA:COOP DE documentation describes an x64 Ultimate ASI Loader named `version.dll` for the DE release. The old `src/loader` source in the checkout is a `vorbisFile.dll` loader for classic GTA San Andreas and is not evidence for a DE-compatible loader. No SA:COOP installation or active key configuration was found in the scoped game tree.

### Reference signature verifier and target results

At the time of Milestone 1C, `reference/sa-coop-de-main/tools/de_sigcheck.py` had not been run: Python and Capstone were unavailable. Its fixed sibling paths and in-tree report output were also unsuitable for a direct target run. The 1D pre-flight below uses an isolated driver and records the installed-binary results. The checked-in report (`410/410 pass, 51 skipped`) has no executable input hash and remains historical; it is not evidence about the installed binary.

The map inventory contains 31 `map_*.tsv` files and 461 rows: 410 rows with signatures and 51 explicit skips (`17 missing`, `33 offset`, `1 inlined`). Signature row kinds are `fn` (223), `global_ref` (160), `callsite` (24), and `insn` (3). This was an inventory only at the end of Milestone 1C; the installed-image cardinality and instruction checks are recorded under Milestone 1D below. The reference verifier's current-image checks compare signatures with the current/Rockstar Launcher expected RVA. For an optional Steam image it checks uniqueness but does not compare the Steam match with a Steam-specific expected RVA.

Two `fn` rows from `map_core.tsv` were checked separately against the installed executable's executable section using the exact mapped byte patterns. Both had one unique match and were at `.pdata` function starts:

| Candidate | Reference hint RVA | Installed Steam RVA | Result |
|---|---:|---:|---|
| `CGame::Process` | `0x1146380` | `0x1147810` | Unique match; `.pdata` function range ends at `0x1147834` |
| `Render2dStuff` | `0x11507E0` | `0x1151C70` | Unique match; `.pdata` function range ends at `0x1151CB7` |

Targeted result: 2 candidate signatures checked, 2 unique matches, 0 misses or ambiguities. These are only two function signatures from one map. No `global_ref`, `callsite`, `insn`, or other map entry was checked against the installed executable. A signature/location match does not establish function semantics, ABI correctness, safe hook chaining, or runtime stability.

### Candidate callbacks, input, and initialization

| Area | Source evidence and installed-binary result | Assessment and remaining risk |
|---|---|---|
| Game tick | SA:COOP `src/client/app/core/Core.cpp`, `HookGameProcess`, wraps `CGame::Process`; source/map describe a per-frame world tick on the game thread. Map type is `void(void)` and map confidence is H. The pattern uniquely matches the installed image at `0x1147810`, at a `.pdata` function start. | Strong static callback candidate. No hook was installed. Thread, semantics and interference with other hooks were not confirmed in a new runtime session; source evidence and signature placement do not prove the ABI. |
| 2D rendering | The same `Core.cpp`, `HookRender2d`, wraps `Render2dStuff`, calls the original then dispatches overlay drawing. Map describes the 2D phase after world processing/HUD work, with medium confidence (M). The pattern uniquely matches at `0x1151C70`, at a `.pdata` function start. | Best rendering candidate for future validation: use the game's own post-HUD 2D path rather than adding another swap-chain backend alongside ReShade. Draw helpers, render state, call order, and safety remain unverified; no rendering code was run. |
| Window/input | SA:COOP `src/client/shared/ui/input/Input.cpp` subclasses WndProc using `SetWindowLongPtrW`, forwards unconsumed messages, and ignores repeat key-downs using lParam bit 30. Its game-window discovery uses `UnrealWindow`, also present in the ReShade log; source installs input once a usable game window is available. | A first-key-down F10 event forwarded to the game thread is a candidate. ReShade also hooks `user32.dll`; hook ordering, focus, capture, forwarding, and coexistence need controlled runtime validation. No active SA:COOP key config was found, and no F10 conflict can be ruled out. |
| Plugin initialization | StreetStats `src/plugin/Entry.cpp` exports `InitializeASI`, run-once guarded, and starts a worker thread; its `DllMain` only disables thread notifications. The inspected game tree has no ASI loader, so this export has not been invoked by a loader. SA:COOP's old entrypoint initializes from `DllMain`; that lifecycle should not be copied. | A suitable future loader must call `InitializeASI`; the actual loader and call timing are presently unverified. Do not move file I/O or hook work under loader lock. |

The SA:COOP hook declarations treat both original functions as no-argument `void` functions (`VoidFn = void (*)()`), consistent with the `void(void)` map notes. This is source-level type evidence, not proof of binary ABI or safe invocation on this exact build. The game is x64, so no separate x86 calling-convention annotation is relevant to the candidate declarations.

### Loader and integration recommendation recorded at the end of Milestone 1C (historical)

No loader was installed in the inspected game tree or during Milestone 1C. At that time, the least disruptive candidate for later evaluation was the official x64 Ultimate ASI Loader using its `version.dll` proxy path, based on the documentation listing Win64 support. Its exact release binary and VERSION forwarding had not yet been inspected. The exact v10.0.4 findings are recorded in Milestone 1D below.

This remains a recommendation, not a tested installation plan. Before any game-directory change, inspect the exact loader release and its VERSION export forwarding because this executable imports VERSION APIs. Test the loader and StreetStats on a disposable game copy while preserving the existing ReShade `dxgi.dll`; verify that ReShade still initializes and that the loader invokes the export outside loader lock. Do not replace or rename ReShade or Rockstar files.

If runtime work is later authorized, first validate a diagnostic-only initialization path. Then validate a single game-thread callback, input forwarding/edge behavior, and the post-HUD draw callback separately. Read validated game state on the game thread and publish snapshots to the presentation model. Fail closed when any build identity, signature, instruction, or data-layout check is missing or ambiguous. Do not implement telemetry or dashboard drawing based only on the two matches above.

### Remaining unknowns and risks at the end of Milestone 1C

- The complete 410-signature target audit remains outstanding because the reference script requires Python and Capstone and is hardcoded to sibling filenames. Its checked-in result is not target evidence.
- The exact UAL release binary, exports, forwarding behavior, settings, and `InitializeASI` invocation have not been inspected or tested locally.
- No runtime test established hook order, callback thread/lifecycle, WndProc behavior, F10 delivery, ReShade coexistence, render state, or function ABI.
- SA:COOP is not verified as installed in the active game folder, and its active configuration/key bindings are unknown.
- No live game telemetry, supported statistic units, dashboard rendering, or in-game HUD has been validated.

Primary risks remain invalid function calls or layouts after a game update, loader-lock misuse, collisions with existing hooks, swallowed gameplay input, and drawing at an unsafe render phase. The GTA installation was inspected read-only; StreetStats was not loaded into the game.

### Next milestone recorded at the end of Milestone 1C (historical)

The next task was Milestone 1D pre-flight: perform the path-directed signature audit and inspect the exact x64 UAL release before planning any diagnostic runtime validation. That pre-flight is documented below; no runtime test was performed.

## Milestone 1A offline foundation

The active task hardens only code that can be built and tested without GTA. It does not implement hooks, memory access, a renderer, game input, or an in-game HUD.

- `src/game/GameStateSnapshot.h` defines player, vehicle, weapon, world, and performance values with an overall `Unavailable`, `Valid`, or `Invalid` status and per-field `ValueStatus` values. `NullGameStateProvider` returns an unavailable snapshot and supplies no sample telemetry. See `docs/GAME_STATE.md` for the contract and units.
- `DashboardController` remains a game-independent state machine. Its caller supplies a known `GameStateContext`; unknown state must not be converted into false flags for automatic selection.
- `InputManager` remains a pure key-edge detector driven by simulated input in tests. No Windows key polling or window callback is connected.
- Configuration defaults are enabled, F10 virtual key 121, AUTO mode, and a 150 ms context delay. Invalid booleans, virtual keys, and modes fall back to defaults. Delays above 2000 ms are clamped; unparsable delays fall back to 150 ms. The config reports invalid values so initialization can log one warning.
- The config and log test uses a temporary `LOCALAPPDATA` override; it does not write into the user's actual profile. Logging remains explicit append-only calls during initialization and reports write failures through the debugger output.
- `build.bat` runs the CMake build and registered CTest suite before copying the plugin artifact. Passing offline tests does not verify the ASI loader or game integration.
- Offline validation on 2026-11-21 succeeded: `build.bat` built the x64 plugin, CTest passed 1/1 registered test, and the test executable reported 109 successful checks. This is build/test evidence only, not game compatibility evidence.

## Milestone 1B renderer-independent presentation

The presenter in `src/presentation/` combines `DashboardController` state with a `GameStateSnapshot` and produces a `DashboardViewModel`. It exposes header state, compact branding reservation, semantic charcoal/olive/khaki/beige/off-white theme roles, navigation metadata, and ordered sections/rows for all five tabs. The renderer is not implemented and the application does not call the presenter.

Snapshot data uses the shared field statuses `Available`, `NotAvailable`, `Invalid`, and `NotImplemented`. Presentation formatting uses fixed decimal precision, manual comma grouping, fixed `HH:MM`, speed conversion to km/h, readable Boolean labels, and explicit status text. Invalid values do not retain formatted data; each build is stateless so an unavailable sample cannot reuse prior values.

Synthetic snapshots in `tests/fixtures/SyntheticSnapshots.h` are explicitly marked test-only and contain invented values only for offline validation. They are not compiled into the plugin or used as live game data.

GTA DE was subsequently installed and inspected read-only in Milestone 1C. The inspection did not load StreetStats or test game integration. Offline presentation validation remains as recorded above: `build.bat` built the x64 target, CTest passed 1/1 registered test, and the test executable reported 319 successful checks. Milestone 1 remains open.

## Milestone 1D pre-flight: full signature and ASI loader analysis

**Status: pre-flight evidence recorded; Milestone 1D is not complete.** This investigation did not install a loader or ASI plugin, run the game, modify the game or ReShade files, or modify the SA:COOP reference checkout. The only repository edit for this task is this documentation update.

### Target verification and audit method

Before analysis, the target still matched the recorded identity: `SanAndreas.exe` is x64/AMD64, version `1.0.113.49697469`, 89,497,064 bytes, SHA-256 `63E633BB51C35FE35CA98F503B62E7DDB8403ABE4C9D501CFA9162892453846F`.

The stock verifier assumes neighboring `SanAndreas_current.exe`, `SanAndreas_Day1_edition.exe`, and `SanAndreas_steam.exe` files, treats `de_rva` as the current/Rockstar Launcher address, and writes `docs/de/sigcheck.txt` in the reference tree. Those expected RVAs cannot be used as Steam addresses. A temporary directory received an unchanged copy of `de_sigcheck.py` and all 31 map files; SHA-256 checks confirmed that all 32 copies were byte-identical to the reference. The copied verifier itself had no edits. A separate temporary driver imported its `image`, `rows`, `pattern`, and `mem_targets` functions, read the installed executable by absolute path, and wrote JSON output only under `%TEMP%`. The verifier's `main()` was not run.

The target scan uses the same flattened PE image and wildcard patterns as the reference helper. Every unique match was also checked to reside in the target's executable `.text` section. Kind-specific checks were applied where Steam-independent evidence exists. The map's `global=` RVAs are for the current build, so decoded Steam references were not compared to those stale global addresses.

### Full installed-image signature results

| Map row kind | Signature rows | Unique matches in `.text` | Unmatched | Ambiguous | Additional check |
|---|---:|---:|---:|---:|---|
| `fn` | 223 | 223 | 0 | 0 | 202 matches align with `.pdata` function starts; 21 have no `.pdata` start or containing range |
| `global_ref` | 160 | 160 | 0 | 0 | Capstone decoded all 160 target instructions and references; Steam-specific global equality is unavailable in these maps |
| `callsite` | 24 | 24 | 0 | 0 | All 24 site bytes are `E8` |
| `insn` | 3 | 3 | 0 | 0 | Unique signature match only |
| **Total signature rows** | **410** | **410** | **0** | **0** | **0 malformed rows; 0 invalid patterns** |

The other 51 rows are skipped by the source maps: 17 `missing`, 33 `offset`, and 1 `inlined`. All 461 rows across all 31 maps were read. No signature was ambiguous or unmatched in the installed image.

The 21 unique `fn` patterns without a `.pdata` start or containing range are: `CCamera::CamShake`, `CCutsceneMgr::FinishCutscene`, `FindPlayerPed`, `CStreaming::SetMissionDoesntRequireModel`, `CAudioEngine::GetMissionAudioLoadingStatus`, `CRunningScript::UpdateCompareFlag`, `CGameLogic::IsCoopGameGoingOn`, `CPed::CanBeDeleted`, `CPad::Getter_1158F30`, `CPopulation::UpdatePedCount`, `CPhysical::GetHasCollidedWith`, `CGarage::CalcDistToGarageRectangleSquared`, `COnscreenTimer::Init`, `CRunningScript::Init`, `CPedScriptedTaskRecord::GetVacantSlot`, `CPedScriptedTaskRecordData::Flush`, `CFont::SetColor`, `CFont::SetDropColor`, `CPickups::AddToCollectedPickupsArray`, `CGarages::FindSafeHouseIndexForGarageType`, and `CTagManager::SetAlpha`. The maps note that leaf functions may lack `.pdata` entries; these 21 matches are unique executable-section patterns, not independently proven function starts. None of the 223 `fn` sites landed inside another `.pdata` function range.

The two StreetStats-relevant candidates were reconfirmed:

| Candidate | Current-build map RVA | Installed Steam RVA | `.pdata` range | Result |
|---|---:|---:|---:|---|
| `CGame::Process` | `0x1146380` | `0x1147810` | `[0x1147810, 0x1147834)` | Unique pattern at a function start |
| `Render2dStuff` | `0x11507E0` | `0x1151C70` | `[0x1151C70, 0x1151CB7)` | Unique pattern at a function start |

### Candidate hook source and lifecycle assessment

SA:COOP `src/client/app/core/Core.cpp` declares both originals as `VoidFn = void (*)()`; the map describes each as `void(void)`. They have no parameters and return `void`. This is source-level type evidence and is consistent with the x64 target, but it does not prove safe invocation or hook ABI on the live game.

`CGame::Process` is described in the map and `Core.cpp` comment as the per-frame world tick on the game thread. `Render2dStuff` is the 2D frame phase after HUD work; the reference hook calls the original first, then dispatches its overlay. The source also says this phase can run for menus/loading frames without `CGame::Process`. The render thread/lifecycle was not independently observed in a StreetStats runtime.

In the reference, `Core::Init` resolves required addresses, calls `mem::Init()` (MinHook), then creates and enables hooks through `mem::HookFn`. A conflicting pre-existing patch can make hook creation fail; the source does not establish safe chaining with arbitrary plugins. `mem::Shutdown()` disables all MinHook hooks and uninitializes MinHook, but the inspected Windows `DllMain`/core shutdown path does not call it. A future StreetStats hook would need explicit, safe disable/removal and unload coordination. The SA:COOP Windows entry point calls its initialization path from `DllMain`; that lifecycle must not be copied.

### Exact Ultimate ASI Loader binary inspected

The [official releases page](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/tag/v10.0.4) identified v10.0.4, published 2026-11-19, as the latest stable release at inspection time. The downloaded candidate was the official x64 `version-x64.zip` asset from the `x64-latest` release URL. Its extracted `version.dll` reports file/product version `10.0.4`, product `Ultimate-ASI-Loader`, PE32+ AMD64, and size 7,485,072 bytes.

| Artifact | SHA-256 / SHA-512 | Authenticode |
|---|---|---|
| `version.dll` | SHA-256 `0CDD02C8E02E8F79A036DC0EC36ADB040C5011A1030A0CF956188F9111D9199D`; bundled SHA-512 `987730B3BFEBE72F0FAECF9042EF7800F689C5DCAF3EDBD2F80B0445D78DB119419905F0909AC2BF0D79676B71A0B7FD6F17847B361435B530306B0C8317BC75` | `UnknownError`; signer subject and issuer are both `CN=FusionFix`, and Windows reports a chain terminating at an untrusted root |
| `version-x64.zip` | SHA-256 `025FB364C92881E46D9B7622DA54E25FA11CA3E987C16ED2B8F96A1A60B11675` | Not applicable |

The DLL's SHA-512 matches the checksum file bundled in that ZIP. This establishes archive-to-file integrity, not a trusted Authenticode chain or an independently signed publisher digest. The candidate remains in `%TEMP%`; it was not installed.

### VERSION import and forwarding analysis

`SanAndreas.exe` has a normal, non-delay import descriptor for `VERSION.dll` and imports these names: `VerQueryValueA`, `GetFileVersionInfoW`, and `GetFileVersionInfoSizeW`. A read-only scan of the other five local DLLs under `Gameface\Binaries` found no VERSION imports; the executable is the only local binary in that scope that imports it. The three imports are by name, not ordinal.

The host's System32 `version.dll` is a valid Microsoft-signed x64 PE with 17 named exports. The UAL binary exports all 17 names:

`GetFileVersionInfoA`, `GetFileVersionInfoByHandle`, `GetFileVersionInfoExA`, `GetFileVersionInfoExW`, `GetFileVersionInfoSizeA`, `GetFileVersionInfoSizeExA`, `GetFileVersionInfoSizeExW`, `GetFileVersionInfoSizeW`, `GetFileVersionInfoW`, `VerFindFileA`, `VerFindFileW`, `VerInstallFileA`, `VerInstallFileW`, `VerLanguageNameA`, `VerLanguageNameW`, `VerQueryValueA`, and `VerQueryValueW`.

These UAL exports are code-backed thunk exports, not PE forwarder strings. In the v10.0.4 source, [`proxy.cpp`](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/v10.0.4/source/loader/proxy/proxy.cpp) loads the original from `GetSystemDirectoryW(...) + version.dll`, resolves named functions with `GetProcAddress`, and fills the `version` proxy slots; [`x64.def`](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/v10.0.4/source/loader/x64.def), [`exports.inl`](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/v10.0.4/source/loader/proxy/exports.inl), and [`thunks.inl`](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/v10.0.4/source/loader/proxy/thunks.inl) map VERSION names to those thunks. All three functions imported by the game are present by name. The proxy's VERSION ordinal numbers differ from System32's ordinals, so name-based import compatibility is established, while ordinal-import compatibility is not. The inspected game and local dependency imports do not use VERSION ordinals.

On this host, `VERSION.dll` is not listed in the `KnownDLLs` registry key. Under standard Windows unpackaged-app resolution, the application directory is searched before System32 after earlier redirection/loaded-module/KnownDLL checks. Therefore an app-local `version.dll` should satisfy the executable's import and be loaded as the proxy. This is a static loader-resolution conclusion, not an observed game launch; manifests, a preloaded module, or process-specific search changes can still alter runtime behavior. The UAL source explicitly loads the System32 original, so it does not replace the system file. See [Microsoft's DLL search-order documentation](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order).

### ASI discovery, initialization, ReShade, and SA:COOP

The v10.0.4 x64 source and binary corroborate loader support: the inspected binary contains the `InitializeASI` name and imports `GetProcAddress`; source [`plugins.cpp`](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/v10.0.4/source/loader/plugins/plugins.cpp) calls `GetProcAddress(plugin, "InitializeASI")` after loading a `.asi`. The v10.0.4 [loader documentation](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/v10.0.4/readme.md) describes scanning the loader folder, `scripts`, `plugins`, and active update folders; `LoadRecursively` adds one directory level. `LoadPlugins=1`, `LoadFromScriptsOnly=0`, `LoadRecursively=1`, and `DontLoadFromDllMain=1` are documented defaults. With the default, UAL defers plugin loading until game code begins; `InitializeASI` runs after `LoadLibrary` returns and outside the loader lock. Setting `DontLoadFromDllMain=0` loads plugins from the loader's `DllMain` path and must be avoided for StreetStats. `DebugLog=1` writes a loader-named log beside the proxy. StreetStats' existing C-linkage `void InitializeASI()` export matches the name and x64 no-argument call shape; no loader has called it yet.

The version proxy uses a different filename from the installed ReShade `dxgi.dll`, so it avoids a direct proxy-name collision and does not require changing the ReShade installation. UAL also supports x64 `winmm.dll`, and the game imports `WINMM.dll`, but `version.dll` is the narrower, directly imported API path. `dxgi.dll` is already occupied by ReShade; D3D9/D3D11 alternatives would enter the graphics proxy chain and are not preferred. Proxy-level coexistence is plausible; the ReShade hooks on `user32` and graphics APIs mean runtime coexistence remains unproven.

The local `sa-coop-de-main.zip` contains 605 source-archive entries and zero `.dll`, `.asi`, or `.exe` files; it has no `asi-loader` directory or `version.dll`. The requested bundled loader binary is unavailable for comparison. Its README's UAL `version.dll` instructions are source documentation, not binary evidence.

### Recommendation and blockers

The best-supported loader path is the official x64 Ultimate ASI Loader using its app-local `version.dll` proxy. It is a distinct filename from ReShade, is supported by UAL, and the installed executable directly imports the forwarded VERSION APIs. StreetStats can be loaded independently of SA:COOP from the game root as `StreetStats.asi`; preserve the existing `dxgi.dll` and use the default `DontLoadFromDllMain=1` behavior with loader logging enabled for a diagnostic run.

Do not install the downloaded candidate until its untrusted Authenticode chain is resolved or its provenance is otherwise independently accepted. The bundled SHA-512 matches the file but is part of the same release archive. A runtime test must also confirm actual application-directory resolution, VERSION API forwarding, UAL initialization timing, and ReShade coexistence. No loader or plugin was installed in this milestone.

### Exact next diagnostic-only procedure

1. Resolve the candidate's trust decision first; preserve its recorded SHA-256 and compare a trusted publisher digest if one becomes available.
2. In a fresh temporary directory, create a minimal x64 host executable that imports the game's three VERSION APIs and a no-op `DiagnosticProbe.asi`. The probe must do no work in `DllMain`; its `InitializeASI` should only write one timestamped marker to a temporary log and return.
3. Place the candidate proxy beside that host as `version.dll`. Use a `version.ini` with `LoadPlugins=1`, `LoadFromScriptsOnly=0`, `LoadRecursively=0`, `DontLoadFromDllMain=1`, and `DebugLog=1`. Launch only the test host. Confirm the loaded module path is the temp proxy, all three VERSION calls return the same results as a direct System32 baseline, UAL's log records the `.asi`, and the probe marker is written once.
4. Only after that passes, and in a separate authorized task, repeat the same no-op probe in a disposable copy of the GTA installation. Keep the original installation and all ReShade files untouched. Confirm the copied game's loader log and probe marker, then stop. Do not add game memory reads, hooks, input, telemetry, or rendering to this diagnostic proof.

Milestone 1D remains open: this pre-flight did not install a loader, run the standalone diagnostic host, launch GTA, or prove in-game compatibility.
