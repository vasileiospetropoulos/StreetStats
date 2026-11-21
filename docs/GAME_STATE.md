# Game State Snapshot Contract

`src/game/GameStateSnapshot.h` defines the offline boundary between future game-state providers and dashboard features. It does not read game memory, call game functions, or depend on a GTA executable.

## Snapshot status

`GameStateSnapshot::status` uses three states:

- `Unavailable`: no provider sample is available. This is the default and the value returned by `NullGameStateProvider`.
- `Valid`: the provider validated the sample. Individual optional fields may still be empty when that value is not available.
- `Invalid`: the provider attempted a sample but could not validate it. Consumers must ignore all fields in an invalid snapshot.

`GameStateSnapshot::IsValid()` is true only for `Valid`. Availability is represented separately at both the category and field level with `std::optional`. An empty optional means unavailable; it must not be replaced with a guessed zero, empty name, or other placeholder presented as game data.

## Data groups

- `PlayerSnapshot`: display name, health, maximum health, armor, money, wanted level, and in-vehicle state.
- `VehicleSnapshot`: model ID, display name, health, and speed in meters per second.
- `WeaponSnapshot`: ID, display name, armed state, ammunition in clip, and reserve ammunition.
- `WorldSnapshot`: area name, interior state, and in-game hour/minute.
- `PerformanceSnapshot`: frames per second and frame time in milliseconds.

Every value is optional. A provider may publish only the values it can validate. Strings are UTF-8. Providers must normalize source units to the units named by the interface; until a source and conversion are verified, the corresponding optional stays empty.

## Provider interface

`IGameStateProvider::GetSnapshot()` returns a snapshot by value. `NullGameStateProvider` is the safe offline implementation and returns a default `Unavailable` snapshot. It does not contain fabricated telemetry. No current application component reads from a provider; future integration must remain separate from `DashboardController` and pass only validated snapshots or derived context to presentation logic.

## Validation responsibilities

A future provider is responsible for validating its source before setting `status` to `Valid`, checking the lifetime and consistency of any source objects, and leaving unsupported values empty. If a snapshot is `Invalid`, consumers should not make AUTO context decisions from it. In particular, unknown vehicle, weapon, or interior state is not the same as `false`.

This contract is compile-time/offline only. It does not establish any GTA address, memory layout, unit conversion, callback, or renderer.
