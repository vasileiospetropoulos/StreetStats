#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace StreetStats {

enum class SnapshotStatus : std::uint8_t {
    Unavailable,
    Valid,
    Invalid
};

struct PlayerSnapshot {
    std::optional<std::string> displayName;
    std::optional<double> health;
    std::optional<double> maximumHealth;
    std::optional<double> armor;
    std::optional<std::int32_t> money;
    std::optional<std::int32_t> wantedLevel;
    std::optional<bool> isInVehicle;
};

struct VehicleSnapshot {
    std::optional<std::uint32_t> modelId;
    std::optional<std::string> displayName;
    std::optional<double> health;
    std::optional<double> speedMetersPerSecond;
};

struct WeaponSnapshot {
    std::optional<std::uint32_t> id;
    std::optional<std::string> displayName;
    std::optional<bool> isArmed;
    std::optional<std::int32_t> ammunitionInClip;
    std::optional<std::int32_t> reserveAmmunition;
};

struct WorldSnapshot {
    std::optional<std::string> areaName;
    std::optional<bool> isInsideInterior;
    std::optional<std::uint8_t> hour;
    std::optional<std::uint8_t> minute;
};

struct PerformanceSnapshot {
    std::optional<double> framesPerSecond;
    std::optional<double> frameTimeMilliseconds;
};

struct GameStateSnapshot {
    SnapshotStatus status = SnapshotStatus::Unavailable;
    std::optional<PlayerSnapshot> player;
    std::optional<VehicleSnapshot> vehicle;
    std::optional<WeaponSnapshot> weapon;
    std::optional<WorldSnapshot> world;
    std::optional<PerformanceSnapshot> performance;

    [[nodiscard]] bool IsValid() const noexcept {
        return status == SnapshotStatus::Valid;
    }
};

class IGameStateProvider {
public:
    virtual ~IGameStateProvider() = default;
    [[nodiscard]] virtual GameStateSnapshot GetSnapshot() const = 0;
};

class NullGameStateProvider final : public IGameStateProvider {
public:
    [[nodiscard]] GameStateSnapshot GetSnapshot() const override {
        return {};
    }
};

} // namespace StreetStats
