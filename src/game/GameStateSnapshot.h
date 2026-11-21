#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace StreetStats {

enum class SnapshotStatus : std::uint8_t {
    Unavailable,
    Valid,
    Invalid
};

enum class ValueStatus : std::uint8_t {
    Available,
    NotAvailable,
    Invalid,
    NotImplemented
};

template <typename T>
class SnapshotValue final {
public:
    SnapshotValue() noexcept = default;

    [[nodiscard]] static SnapshotValue Available(T value) {
        return SnapshotValue(ValueStatus::Available, std::move(value));
    }

    [[nodiscard]] static SnapshotValue NotAvailable() noexcept {
        return SnapshotValue(ValueStatus::NotAvailable);
    }

    [[nodiscard]] static SnapshotValue Invalid() noexcept {
        return SnapshotValue(ValueStatus::Invalid);
    }

    [[nodiscard]] static SnapshotValue NotImplemented() noexcept {
        return SnapshotValue(ValueStatus::NotImplemented);
    }

    [[nodiscard]] ValueStatus Status() const noexcept {
        return status_;
    }

    [[nodiscard]] const T* Get() const noexcept {
        return status_ == ValueStatus::Available && value_.has_value() ? &*value_ : nullptr;
    }

    [[nodiscard]] bool HasValue() const noexcept {
        return Get() != nullptr;
    }

private:
    explicit SnapshotValue(const ValueStatus status) noexcept
        : status_(status) {}

    SnapshotValue(const ValueStatus status, T value)
        : status_(status),
          value_(std::move(value)) {}

    ValueStatus status_ = ValueStatus::NotAvailable;
    std::optional<T> value_;
};

struct PlayerSnapshot {
    SnapshotValue<std::string> displayName;
    SnapshotValue<std::string> state;
    SnapshotValue<std::uint32_t> modelId;
    SnapshotValue<double> health;
    SnapshotValue<double> maximumHealth;
    SnapshotValue<double> armor;
    SnapshotValue<std::int64_t> money;
    SnapshotValue<double> positionX;
    SnapshotValue<double> positionY;
    SnapshotValue<double> positionZ;
    SnapshotValue<double> headingDegrees;
    SnapshotValue<std::string> currentZone;
    SnapshotValue<std::int32_t> interiorId;
    SnapshotValue<std::int32_t> wantedLevel;
    SnapshotValue<bool> isInVehicle;
};

enum class VehicleOccupantRole : std::uint8_t {
    Driver,
    Passenger
};

struct VehicleSnapshot {
    SnapshotValue<std::string> displayName;
    SnapshotValue<std::uint32_t> modelId;
    SnapshotValue<double> speedMetersPerSecond;
    SnapshotValue<double> health;
    SnapshotValue<double> positionX;
    SnapshotValue<double> positionY;
    SnapshotValue<double> positionZ;
    SnapshotValue<double> headingDegrees;
    SnapshotValue<bool> engineOn;
    SnapshotValue<std::string> type;
    SnapshotValue<VehicleOccupantRole> occupantRole;
};

struct WeaponSnapshot {
    SnapshotValue<std::string> displayName;
    SnapshotValue<std::uint32_t> id;
    SnapshotValue<std::int32_t> slot;
    SnapshotValue<std::int32_t> currentAmmunition;
    SnapshotValue<std::int32_t> totalAmmunition;
    SnapshotValue<std::string> state;
};

struct WorldSnapshot {
    SnapshotValue<std::string> areaName;
    SnapshotValue<std::string> currentZone;
    SnapshotValue<bool> isInsideInterior;
    SnapshotValue<std::int32_t> interiorId;
    SnapshotValue<std::uint8_t> hour;
    SnapshotValue<std::uint8_t> minute;
    SnapshotValue<std::int32_t> weatherId;
    SnapshotValue<std::string> weatherName;
    SnapshotValue<std::int32_t> wantedLevel;
};

struct PerformanceSnapshot {
    SnapshotValue<double> framesPerSecond;
    SnapshotValue<double> frameTimeMilliseconds;
    SnapshotValue<double> averageFramesPerSecond;
    SnapshotValue<double> minimumFramesPerSecond;
    SnapshotValue<double> maximumFramesPerSecond;
    SnapshotValue<std::string> pluginStatus;
    SnapshotValue<std::string> diagnosticStatus;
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
