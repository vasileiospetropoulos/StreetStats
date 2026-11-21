# Game State Snapshot Contract

`src/game/GameStateSnapshot.h` defines the offline boundary between future game-state providers and dashboard features. It does not read game memory, call game functions, or depend on a GTA executable.

## Snapshot status

`GameStateSnapshot::status` describes the entire sample and uses three states:

- `Unavailable`: no provider sample is available. This is the default and the value returned by `NullGameStateProvider`.
- `Valid`: the provider validated the sample. Individual optional fields may still be empty when that value is not available.
- `Invalid`: the provider attempted a sample but could not validate it. Consumers must ignore all fields in an invalid snapshot.

`GameStateSnapshot::IsValid()` is true only for `Valid`. Each category remains optional. Individual fields use `SnapshotValue<T>` and the shared `ValueStatus` states:

- `Available`: carries a value that the provider declares valid.
- `NotAvailable`: the value is not present in this sample.
- `Invalid`: a value was observed but failed provider validation.
- `NotImplemented`: the provider does not yet support this value.

Only `Available` carries a value. Missing data must not be replaced with a guessed zero, empty name, or other placeholder presented as game data. The presentation model uses these same statuses for display rows; see [the presentation model](PRESENTATION_MODEL.md).

## Data groups

- `PlayerSnapshot`: state, display name, model ID, health, maximum health, armor, money, position, heading, zone, interior ID, wanted level, and in-vehicle state.
- `VehicleSnapshot`: display name, model ID, speed in meters per second, health, position, heading, engine state, type, and driver/passenger role.
- `WeaponSnapshot`: display name, ID, slot, current and total ammunition, and state.
- `WorldSnapshot`: area, zone, interior/exterior state, interior ID, in-game hour/minute, weather ID/name, and wanted level.
- `PerformanceSnapshot`: current, average, minimum, and maximum FPS, frame time in milliseconds, plugin status, and diagnostic status.

Every field is a `SnapshotValue<T>` and defaults to `NotAvailable`. A provider may publish only values it can validate. Strings are UTF-8. Vehicle speed is expressed in meters per second in the snapshot; the presentation model converts it to km/h. Providers must verify source units before publishing a value.

## Provider interface

`IGameStateProvider::GetSnapshot()` returns a snapshot by value. `NullGameStateProvider` is the safe offline implementation and returns a default `Unavailable` snapshot. It does not contain fabricated telemetry. No current application component reads from a provider; future integration must remain separate from `DashboardController` and pass only validated snapshots or derived context to presentation logic.

## Validation responsibilities

A future provider is responsible for validating its source before setting `status` to `Valid`, checking the lifetime and consistency of any source objects, and leaving unsupported values empty. If a snapshot is `Invalid`, consumers should not make AUTO context decisions from it. In particular, unknown vehicle, weapon, or interior state is not the same as `false`.

This contract is compile-time/offline only. It does not establish any GTA address, memory layout, unit conversion, callback, or renderer. Test-only synthetic snapshots live under `tests/fixtures/` and are not consumed by the application.
