# Offline Dashboard Presentation Model

`src/presentation/DashboardPresentation.h` and `.cpp` turn a `GameStateSnapshot` plus the current `DashboardController` state into a renderer-independent `DashboardViewModel`.

## Data flow

```text
IGameStateProvider -> GameStateSnapshot ----+
                                             +-> DashboardPresenter::Build -> DashboardViewModel -> future renderer
DashboardController ------------------------+
```

The presenter reads controller state; it does not change it. It creates all five tab models on each build, in the established PLAYER, VEHICLE, WEAPON, WORLD, PERFORMANCE order. The header reports dashboard visibility, AUTO/MANUAL mode, selected tab, brand text, and a reserved compact branding area. It does not load or draw the logo.

Each tab contains ordered sections and rows. A row has an English label and a `ValuePresentation` containing a shared `ValueStatus`, formatted text, and its status label. A future renderer should consume this model and should not read `GameStateSnapshot`, game memory, or controller internals itself.

## Availability and validity

`SnapshotStatus` describes the whole sample. `Unavailable` maps every row to `NOT AVAILABLE`; `Invalid` maps every row to `INVALID`; a `Valid` snapshot allows each field's `ValueStatus` to be considered independently. Missing optional groups are `NOT AVAILABLE`.

`SnapshotValue<T>` carries one of the shared field states: `Available`, `NotAvailable`, `Invalid`, or `NotImplemented`. Only `Available` carries a value. The presenter also validates display-sensitive values: non-finite numbers, negative health/speed/ammunition/performance values, blank text, and out-of-range clock values become `INVALID`. Invalid rows have no formatted value, so a renderer cannot accidentally show a bad number as real information.

The status labels are fixed English strings: `AVAILABLE`, `NOT AVAILABLE`, `INVALID`, and `NOT IMPLEMENTED`. Unavailable and invalid values are never substituted with numeric zero or stale data. The presenter is stateless, so each build reflects only its input snapshot.

## Formatting rules

- Player and vehicle coordinates use two decimal places.
- Heading uses one decimal place and the `deg` suffix.
- Vehicle speed is converted from the snapshot's meters-per-second value to one decimal place in `km/h`.
- Health, armor, FPS, and speed use one decimal place; frame time uses two decimal places.
- In-game time uses zero-padded `HH:MM` and is invalid outside the 24-hour clock range.
- Money uses a comma as the grouping separator. Integer and decimal formatting is implemented without the machine locale.
- Boolean values use readable labels such as `YES`/`NO`, `ON`/`OFF`, and `INTERIOR`/`EXTERIOR`.

These are presentation conventions only. They do not verify the meaning, units, or source of any future game value.

## Visual identity

The view model exposes semantic roles for charcoal background/surface, olive and khaki accents, and beige/off-white text. It also marks the layout as compact and reserves a small branding area in the header. The roles let a future renderer apply the StreetStats direction without coupling this layer to colors, image loading, a graphics API, or a rendering framework.

## Synthetic test fixtures

`tests/fixtures/SyntheticSnapshots.h` contains synthetic walking, armed, driving, interior, partial, unavailable, invalid, and performance-unavailable snapshots. The file is explicitly marked as test-only invented data. These fixtures are compiled into the test executable only; there is no preview mode and the application does not use their values.

## Current boundary

The presentation model is offline and is not connected to the plugin application. No GTA hooks, telemetry reads, keyboard polling, HUD drawing, logo rendering, or renderer framework are implemented. The user reports that GTA DE is now installed, but this milestone did not inspect the executable or test runtime compatibility.
