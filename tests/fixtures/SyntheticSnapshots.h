#pragma once

// SYNTHETIC TEST FIXTURES ONLY. These values are invented for offline tests and are not live GTA data.

#include "game/GameStateSnapshot.h"

#include <limits>
#include <string>

namespace StreetStats::TestFixtures {

inline GameStateSnapshot MakeSyntheticDashboardSnapshot() {
    GameStateSnapshot snapshot;
    snapshot.status = SnapshotStatus::Valid;

    snapshot.player.emplace();
    snapshot.player->displayName = SnapshotValue<std::string>::Available("CJ [SYNTHETIC]");
    snapshot.player->state = SnapshotValue<std::string>::Available("ON FOOT [SYNTHETIC]");
    snapshot.player->modelId = SnapshotValue<std::uint32_t>::Available(7);
    snapshot.player->health = SnapshotValue<double>::Available(87.5);
    snapshot.player->maximumHealth = SnapshotValue<double>::Available(100.0);
    snapshot.player->armor = SnapshotValue<double>::Available(25.0);
    snapshot.player->money = SnapshotValue<std::int64_t>::Available(1234567);
    snapshot.player->positionX = SnapshotValue<double>::Available(120.5);
    snapshot.player->positionY = SnapshotValue<double>::Available(-45.25);
    snapshot.player->positionZ = SnapshotValue<double>::Available(8.0);
    snapshot.player->headingDegrees = SnapshotValue<double>::Available(90.0);
    snapshot.player->currentZone = SnapshotValue<std::string>::Available("Ganton [SYNTHETIC]");
    snapshot.player->interiorId = SnapshotValue<std::int32_t>::Available(0);
    snapshot.player->wantedLevel = SnapshotValue<std::int32_t>::Available(1);
    snapshot.player->isInVehicle = SnapshotValue<bool>::Available(false);

    snapshot.vehicle.emplace();
    snapshot.vehicle->displayName = SnapshotValue<std::string>::Available("Synthetic Sedan");
    snapshot.vehicle->modelId = SnapshotValue<std::uint32_t>::Available(400);
    snapshot.vehicle->speedMetersPerSecond = SnapshotValue<double>::Available(20.0);
    snapshot.vehicle->health = SnapshotValue<double>::Available(812.5);
    snapshot.vehicle->positionX = SnapshotValue<double>::Available(10.25);
    snapshot.vehicle->positionY = SnapshotValue<double>::Available(20.5);
    snapshot.vehicle->positionZ = SnapshotValue<double>::Available(3.0);
    snapshot.vehicle->headingDegrees = SnapshotValue<double>::Available(180.0);
    snapshot.vehicle->engineOn = SnapshotValue<bool>::Available(true);
    snapshot.vehicle->type = SnapshotValue<std::string>::Available("CAR [SYNTHETIC]");
    snapshot.vehicle->occupantRole = SnapshotValue<VehicleOccupantRole>::Available(VehicleOccupantRole::Driver);

    snapshot.weapon.emplace();
    snapshot.weapon->displayName = SnapshotValue<std::string>::Available("Synthetic Pistol");
    snapshot.weapon->id = SnapshotValue<std::uint32_t>::Available(24);
    snapshot.weapon->slot = SnapshotValue<std::int32_t>::Available(2);
    snapshot.weapon->currentAmmunition = SnapshotValue<std::int32_t>::Available(12);
    snapshot.weapon->totalAmmunition = SnapshotValue<std::int32_t>::Available(60);
    snapshot.weapon->state = SnapshotValue<std::string>::Available("READY [SYNTHETIC]");

    snapshot.world.emplace();
    snapshot.world->areaName = SnapshotValue<std::string>::Available("Los Santos [SYNTHETIC]");
    snapshot.world->currentZone = SnapshotValue<std::string>::Available("Ganton [SYNTHETIC]");
    snapshot.world->isInsideInterior = SnapshotValue<bool>::Available(false);
    snapshot.world->interiorId = SnapshotValue<std::int32_t>::Available(0);
    snapshot.world->hour = SnapshotValue<std::uint8_t>::Available(9);
    snapshot.world->minute = SnapshotValue<std::uint8_t>::Available(5);
    snapshot.world->weatherId = SnapshotValue<std::int32_t>::Available(3);
    snapshot.world->weatherName = SnapshotValue<std::string>::Available("Clear [SYNTHETIC]");
    snapshot.world->wantedLevel = SnapshotValue<std::int32_t>::Available(1);

    snapshot.performance.emplace();
    snapshot.performance->framesPerSecond = SnapshotValue<double>::Available(59.94);
    snapshot.performance->frameTimeMilliseconds = SnapshotValue<double>::Available(16.68);
    snapshot.performance->averageFramesPerSecond = SnapshotValue<double>::Available(58.5);
    snapshot.performance->minimumFramesPerSecond = SnapshotValue<double>::Available(42.0);
    snapshot.performance->maximumFramesPerSecond = SnapshotValue<double>::Available(60.0);
    snapshot.performance->pluginStatus = SnapshotValue<std::string>::Available("READY [SYNTHETIC]");
    snapshot.performance->diagnosticStatus = SnapshotValue<std::string>::Available("OK [SYNTHETIC]");

    return snapshot;
}

inline GameStateSnapshot MakeSyntheticWalkingSnapshot() {
    GameStateSnapshot snapshot = MakeSyntheticDashboardSnapshot();
    snapshot.player->state = SnapshotValue<std::string>::Available("ON FOOT [SYNTHETIC]");
    snapshot.player->isInVehicle = SnapshotValue<bool>::Available(false);
    snapshot.weapon->state = SnapshotValue<std::string>::Available("UNARMED [SYNTHETIC]");
    return snapshot;
}

inline GameStateSnapshot MakeSyntheticArmedSnapshot() {
    GameStateSnapshot snapshot = MakeSyntheticWalkingSnapshot();
    snapshot.weapon->state = SnapshotValue<std::string>::Available("ARMED [SYNTHETIC]");
    return snapshot;
}

inline GameStateSnapshot MakeSyntheticDrivingSnapshot() {
    GameStateSnapshot snapshot = MakeSyntheticDashboardSnapshot();
    snapshot.player->state = SnapshotValue<std::string>::Available("DRIVING [SYNTHETIC]");
    snapshot.player->isInVehicle = SnapshotValue<bool>::Available(true);
    snapshot.vehicle->occupantRole = SnapshotValue<VehicleOccupantRole>::Available(VehicleOccupantRole::Driver);
    return snapshot;
}

inline GameStateSnapshot MakeSyntheticInteriorSnapshot() {
    GameStateSnapshot snapshot = MakeSyntheticWalkingSnapshot();
    snapshot.world->areaName = SnapshotValue<std::string>::Available("Interior [SYNTHETIC]");
    snapshot.world->isInsideInterior = SnapshotValue<bool>::Available(true);
    snapshot.world->interiorId = SnapshotValue<std::int32_t>::Available(7);
    snapshot.player->interiorId = SnapshotValue<std::int32_t>::Available(7);
    return snapshot;
}

inline GameStateSnapshot MakeSyntheticPartialPlayerSnapshot() {
    GameStateSnapshot snapshot;
    snapshot.status = SnapshotStatus::Valid;
    snapshot.player.emplace();
    snapshot.player->displayName = SnapshotValue<std::string>::Available("CJ [SYNTHETIC PARTIAL]");
    snapshot.player->health = SnapshotValue<double>::Available(73.26);
    snapshot.player->money = SnapshotValue<std::int64_t>::NotImplemented();
    return snapshot;
}

inline GameStateSnapshot MakeSyntheticUnavailableSnapshot() {
    return {};
}

inline GameStateSnapshot MakeSyntheticInvalidSnapshot() {
    GameStateSnapshot snapshot = MakeSyntheticDashboardSnapshot();
    snapshot.status = SnapshotStatus::Invalid;
    return snapshot;
}

inline GameStateSnapshot MakeSyntheticInvalidFieldSnapshot() {
    GameStateSnapshot snapshot = MakeSyntheticDashboardSnapshot();
    snapshot.player->health = SnapshotValue<double>::Available(std::numeric_limits<double>::quiet_NaN());
    return snapshot;
}

inline GameStateSnapshot MakeSyntheticPerformanceUnavailableSnapshot() {
    GameStateSnapshot snapshot;
    snapshot.status = SnapshotStatus::Valid;
    snapshot.performance.emplace();
    snapshot.performance->pluginStatus = SnapshotValue<std::string>::NotImplemented();
    return snapshot;
}

} // namespace StreetStats::TestFixtures
