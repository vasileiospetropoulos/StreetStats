#include "presentation/DashboardPresentation.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>

namespace StreetStats {
namespace {

constexpr std::array<DashboardTab, 5> kTabs{
    DashboardTab::Player,
    DashboardTab::Vehicle,
    DashboardTab::Weapon,
    DashboardTab::World,
    DashboardTab::Performance
};

ValuePresentation StatusValue(const ValueStatus status) {
    const std::string label(ValueStatusLabel(status));
    return ValuePresentation{status, {}, label};
}

ValuePresentation AvailableValue(std::string formattedValue) {
    return ValuePresentation{
        ValueStatus::Available,
        std::move(formattedValue),
        std::string(ValueStatusLabel(ValueStatus::Available))
    };
}

ValueStatus SnapshotValueStatus(const SnapshotStatus status) noexcept {
    switch (status) {
    case SnapshotStatus::Unavailable:
        return ValueStatus::NotAvailable;
    case SnapshotStatus::Valid:
        return ValueStatus::Available;
    case SnapshotStatus::Invalid:
        return ValueStatus::Invalid;
    }
    return ValueStatus::Invalid;
}

template <typename Group, typename T>
const SnapshotValue<T>* Field(
    const std::optional<Group>& group,
    const SnapshotValue<T> Group::* member) noexcept {
    return group.has_value() ? &(group.value().*member) : nullptr;
}

template <typename T, typename Formatter>
ValuePresentation PresentField(
    const GameStateSnapshot& snapshot,
    const SnapshotValue<T>* field,
    Formatter&& formatter) {
    const ValueStatus snapshotState = SnapshotValueStatus(snapshot.status);
    if (snapshotState != ValueStatus::Available) {
        return StatusValue(snapshotState);
    }

    if (field == nullptr) {
        return StatusValue(ValueStatus::NotAvailable);
    }

    if (field->Status() != ValueStatus::Available) {
        return StatusValue(field->Status());
    }

    const T* value = field->Get();
    if (value == nullptr) {
        return StatusValue(ValueStatus::Invalid);
    }

    std::optional<std::string> formattedValue = std::forward<Formatter>(formatter)(*value);
    if (!formattedValue.has_value()) {
        return StatusValue(ValueStatus::Invalid);
    }

    return AvailableValue(std::move(*formattedValue));
}

std::string FormatUnsignedPlain(std::uint64_t value) {
    std::array<char, 32> digits{};
    std::size_t length = 0;
    do {
        digits[length++] = static_cast<char>('0' + (value % 10));
        value /= 10;
    } while (value != 0);

    std::string formatted;
    formatted.reserve(length);
    while (length > 0) {
        formatted.push_back(digits[--length]);
    }
    return formatted;
}

std::string FormatGroupedUnsigned(std::uint64_t value) {
    const std::string digits = FormatUnsignedPlain(value);
    std::string formatted;
    formatted.reserve(digits.size() + digits.size() / 3);

    for (std::size_t index = 0; index < digits.size(); ++index) {
        if (index != 0 && (digits.size() - index) % 3 == 0) {
            formatted.push_back(',');
        }
        formatted.push_back(digits[index]);
    }
    return formatted;
}

std::string FormatGroupedSigned(const std::int64_t value) {
    const bool negative = value < 0;
    const std::uint64_t magnitude = negative
        ? static_cast<std::uint64_t>(-(value + 1)) + 1
        : static_cast<std::uint64_t>(value);
    std::string formatted = FormatGroupedUnsigned(magnitude);
    if (negative) {
        formatted.insert(formatted.begin(), '-');
    }
    return formatted;
}

std::optional<std::string> FormatFixed(
    const double value,
    const int precision,
    const std::string_view suffix = {}) {
    if (!std::isfinite(value)) {
        return std::nullopt;
    }

    std::array<char, 512> buffer{};
    const auto result = std::to_chars(
        buffer.data(),
        buffer.data() + buffer.size(),
        value,
        std::chars_format::fixed,
        precision);
    if (result.ec != std::errc{}) {
        return std::nullopt;
    }

    std::string formatted(buffer.data(), result.ptr);
    formatted.append(suffix);
    return formatted;
}

std::optional<std::string> FormatNonNegativeFixed(
    const double value,
    const int precision,
    const std::string_view suffix = {}) {
    if (value < 0.0) {
        return std::nullopt;
    }
    return FormatFixed(value, precision, suffix);
}

std::optional<std::string> FormatString(const std::string& value) {
    const bool blank = std::all_of(value.begin(), value.end(), [](const char character) {
        return character == ' ' || character == '\t' || character == '\r' || character == '\n';
    });
    if (blank) {
        return std::nullopt;
    }
    return value;
}

std::optional<std::string> FormatBoolean(const bool value, const char* trueLabel, const char* falseLabel) {
    return value ? trueLabel : falseLabel;
}

template <typename T>
std::optional<std::string> FormatInteger(const T value) {
    if constexpr (std::is_signed_v<T>) {
        return FormatGroupedSigned(static_cast<std::int64_t>(value));
    } else {
        return FormatUnsignedPlain(static_cast<std::uint64_t>(value));
    }
}

std::optional<std::string> FormatNonNegativeInteger(const std::int32_t value) {
    if (value < 0) {
        return std::nullopt;
    }
    return FormatUnsignedPlain(static_cast<std::uint64_t>(value));
}

std::optional<std::string> FormatOccupantRole(const VehicleOccupantRole role) {
    switch (role) {
    case VehicleOccupantRole::Driver:
        return "DRIVER";
    case VehicleOccupantRole::Passenger:
        return "PASSENGER";
    }
    return std::nullopt;
}

ValuePresentation PresentTime(
    const GameStateSnapshot& snapshot,
    const SnapshotValue<std::uint8_t>* hour,
    const SnapshotValue<std::uint8_t>* minute) {
    const ValueStatus snapshotState = SnapshotValueStatus(snapshot.status);
    if (snapshotState != ValueStatus::Available) {
        return StatusValue(snapshotState);
    }
    if (hour == nullptr || minute == nullptr) {
        return StatusValue(ValueStatus::NotAvailable);
    }

    const ValueStatus hourStatus = hour->Status();
    const ValueStatus minuteStatus = minute->Status();
    if (hourStatus == ValueStatus::Invalid || minuteStatus == ValueStatus::Invalid) {
        return StatusValue(ValueStatus::Invalid);
    }
    if (hourStatus == ValueStatus::NotImplemented || minuteStatus == ValueStatus::NotImplemented) {
        return StatusValue(ValueStatus::NotImplemented);
    }
    if (hourStatus != ValueStatus::Available || minuteStatus != ValueStatus::Available) {
        return StatusValue(ValueStatus::NotAvailable);
    }

    const std::uint8_t* hourValue = hour->Get();
    const std::uint8_t* minuteValue = minute->Get();
    if (hourValue == nullptr || minuteValue == nullptr || *hourValue > 23 || *minuteValue > 59) {
        return StatusValue(ValueStatus::Invalid);
    }

    std::string formatted;
    if (*hourValue < 10) {
        formatted.push_back('0');
    }
    formatted += FormatUnsignedPlain(*hourValue);
    formatted.push_back(':');
    if (*minuteValue < 10) {
        formatted.push_back('0');
    }
    formatted += FormatUnsignedPlain(*minuteValue);
    return AvailableValue(std::move(formatted));
}

InformationRowViewModel Row(std::string label, ValuePresentation value) {
    return InformationRowViewModel{std::move(label), std::move(value)};
}

template <typename T, typename Formatter>
InformationRowViewModel DataRow(
    std::string label,
    const GameStateSnapshot& snapshot,
    const SnapshotValue<T>* field,
    Formatter&& formatter) {
    return Row(std::move(label), PresentField(snapshot, field, std::forward<Formatter>(formatter)));
}

InformationRowViewModel TimeRow(
    const GameStateSnapshot& snapshot,
    const SnapshotValue<std::uint8_t>* hour,
    const SnapshotValue<std::uint8_t>* minute) {
    return Row("In-game time", PresentTime(snapshot, hour, minute));
}

InformationSectionViewModel Section(
    std::string title,
    std::vector<InformationRowViewModel> rows) {
    return InformationSectionViewModel{std::move(title), std::move(rows)};
}

DashboardTabViewModel BuildPlayerTab(const GameStateSnapshot& snapshot) {
    DashboardTabViewModel tab{DashboardTab::Player, std::string(DashboardTabLabel(DashboardTab::Player)), {}};
    tab.sections.push_back(Section("PLAYER", {
        DataRow("Player state", snapshot, Field(snapshot.player, &PlayerSnapshot::state), FormatString),
        DataRow("Display name", snapshot, Field(snapshot.player, &PlayerSnapshot::displayName), FormatString),
        DataRow("Model ID", snapshot, Field(snapshot.player, &PlayerSnapshot::modelId), FormatInteger<std::uint32_t>),
        DataRow("In vehicle", snapshot, Field(snapshot.player, &PlayerSnapshot::isInVehicle),
            [](const bool value) { return FormatBoolean(value, "YES", "NO"); })
    }));
    tab.sections.push_back(Section("VITALS AND FINANCES", {
        DataRow("Health", snapshot, Field(snapshot.player, &PlayerSnapshot::health),
            [](const double value) { return FormatNonNegativeFixed(value, 1); }),
        DataRow("Maximum health", snapshot, Field(snapshot.player, &PlayerSnapshot::maximumHealth),
            [](const double value) { return FormatNonNegativeFixed(value, 1); }),
        DataRow("Armor", snapshot, Field(snapshot.player, &PlayerSnapshot::armor),
            [](const double value) { return FormatNonNegativeFixed(value, 1); }),
        DataRow("Money", snapshot, Field(snapshot.player, &PlayerSnapshot::money), FormatInteger<std::int64_t>),
        DataRow("Wanted level", snapshot, Field(snapshot.player, &PlayerSnapshot::wantedLevel), FormatInteger<std::int32_t>)
    }));
    tab.sections.push_back(Section("LOCATION", {
        DataRow("Position X", snapshot, Field(snapshot.player, &PlayerSnapshot::positionX),
            [](const double value) { return FormatFixed(value, 2); }),
        DataRow("Position Y", snapshot, Field(snapshot.player, &PlayerSnapshot::positionY),
            [](const double value) { return FormatFixed(value, 2); }),
        DataRow("Position Z", snapshot, Field(snapshot.player, &PlayerSnapshot::positionZ),
            [](const double value) { return FormatFixed(value, 2); }),
        DataRow("Heading", snapshot, Field(snapshot.player, &PlayerSnapshot::headingDegrees),
            [](const double value) { return FormatFixed(value, 1, " deg"); }),
        DataRow("Current zone", snapshot, Field(snapshot.player, &PlayerSnapshot::currentZone), FormatString),
        DataRow("Interior ID", snapshot, Field(snapshot.player, &PlayerSnapshot::interiorId), FormatInteger<std::int32_t>)
    }));
    return tab;
}

DashboardTabViewModel BuildVehicleTab(const GameStateSnapshot& snapshot) {
    DashboardTabViewModel tab{DashboardTab::Vehicle, std::string(DashboardTabLabel(DashboardTab::Vehicle)), {}};
    tab.sections.push_back(Section("VEHICLE", {
        DataRow("Vehicle name", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::displayName), FormatString),
        DataRow("Model ID", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::modelId), FormatInteger<std::uint32_t>),
        DataRow("Vehicle type", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::type), FormatString),
        DataRow("Driver / passenger", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::occupantRole), FormatOccupantRole)
    }));
    tab.sections.push_back(Section("CONDITION", {
        DataRow("Speed", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::speedMetersPerSecond),
            [](const double value) { return FormatNonNegativeFixed(value * 3.6, 1, " km/h"); }),
        DataRow("Vehicle health", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::health),
            [](const double value) { return FormatNonNegativeFixed(value, 1); }),
        DataRow("Engine", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::engineOn),
            [](const bool value) { return FormatBoolean(value, "ON", "OFF"); })
    }));
    tab.sections.push_back(Section("LOCATION", {
        DataRow("Position X", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::positionX),
            [](const double value) { return FormatFixed(value, 2); }),
        DataRow("Position Y", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::positionY),
            [](const double value) { return FormatFixed(value, 2); }),
        DataRow("Position Z", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::positionZ),
            [](const double value) { return FormatFixed(value, 2); }),
        DataRow("Heading", snapshot, Field(snapshot.vehicle, &VehicleSnapshot::headingDegrees),
            [](const double value) { return FormatFixed(value, 1, " deg"); })
    }));
    return tab;
}

DashboardTabViewModel BuildWeaponTab(const GameStateSnapshot& snapshot) {
    DashboardTabViewModel tab{DashboardTab::Weapon, std::string(DashboardTabLabel(DashboardTab::Weapon)), {}};
    tab.sections.push_back(Section("WEAPON", {
        DataRow("Weapon name", snapshot, Field(snapshot.weapon, &WeaponSnapshot::displayName), FormatString),
        DataRow("Weapon ID", snapshot, Field(snapshot.weapon, &WeaponSnapshot::id), FormatInteger<std::uint32_t>),
        DataRow("Weapon slot", snapshot, Field(snapshot.weapon, &WeaponSnapshot::slot), FormatInteger<std::int32_t>),
        DataRow("Weapon state", snapshot, Field(snapshot.weapon, &WeaponSnapshot::state), FormatString)
    }));
    tab.sections.push_back(Section("AMMUNITION", {
        DataRow("Current ammunition", snapshot, Field(snapshot.weapon, &WeaponSnapshot::currentAmmunition),
            FormatNonNegativeInteger),
        DataRow("Total ammunition", snapshot, Field(snapshot.weapon, &WeaponSnapshot::totalAmmunition),
            FormatNonNegativeInteger)
    }));
    return tab;
}

DashboardTabViewModel BuildWorldTab(const GameStateSnapshot& snapshot) {
    DashboardTabViewModel tab{DashboardTab::World, std::string(DashboardTabLabel(DashboardTab::World)), {}};
    tab.sections.push_back(Section("AREA", {
        DataRow("Current area", snapshot, Field(snapshot.world, &WorldSnapshot::areaName), FormatString),
        DataRow("Current zone", snapshot, Field(snapshot.world, &WorldSnapshot::currentZone), FormatString),
        DataRow("Interior / exterior", snapshot, Field(snapshot.world, &WorldSnapshot::isInsideInterior),
            [](const bool value) { return FormatBoolean(value, "INTERIOR", "EXTERIOR"); }),
        DataRow("Interior ID", snapshot, Field(snapshot.world, &WorldSnapshot::interiorId), FormatInteger<std::int32_t>),
        TimeRow(snapshot, Field(snapshot.world, &WorldSnapshot::hour), Field(snapshot.world, &WorldSnapshot::minute))
    }));
    tab.sections.push_back(Section("WORLD STATE", {
        DataRow("Weather ID", snapshot, Field(snapshot.world, &WorldSnapshot::weatherId), FormatInteger<std::int32_t>),
        DataRow("Weather", snapshot, Field(snapshot.world, &WorldSnapshot::weatherName), FormatString),
        DataRow("Wanted level", snapshot, Field(snapshot.world, &WorldSnapshot::wantedLevel), FormatInteger<std::int32_t>)
    }));
    return tab;
}

DashboardTabViewModel BuildPerformanceTab(const GameStateSnapshot& snapshot) {
    DashboardTabViewModel tab{
        DashboardTab::Performance,
        std::string(DashboardTabLabel(DashboardTab::Performance)),
        {}
    };
    tab.sections.push_back(Section("PERFORMANCE", {
        DataRow("FPS", snapshot, Field(snapshot.performance, &PerformanceSnapshot::framesPerSecond),
            [](const double value) { return FormatNonNegativeFixed(value, 1, " FPS"); }),
        DataRow("Frame time", snapshot, Field(snapshot.performance, &PerformanceSnapshot::frameTimeMilliseconds),
            [](const double value) { return FormatNonNegativeFixed(value, 2, " ms"); }),
        DataRow("Average FPS", snapshot, Field(snapshot.performance, &PerformanceSnapshot::averageFramesPerSecond),
            [](const double value) { return FormatNonNegativeFixed(value, 1, " FPS"); }),
        DataRow("Minimum FPS", snapshot, Field(snapshot.performance, &PerformanceSnapshot::minimumFramesPerSecond),
            [](const double value) { return FormatNonNegativeFixed(value, 1, " FPS"); }),
        DataRow("Maximum FPS", snapshot, Field(snapshot.performance, &PerformanceSnapshot::maximumFramesPerSecond),
            [](const double value) { return FormatNonNegativeFixed(value, 1, " FPS"); })
    }));
    tab.sections.push_back(Section("STATUS", {
        DataRow("Plugin status", snapshot, Field(snapshot.performance, &PerformanceSnapshot::pluginStatus), FormatString),
        DataRow("Diagnostic status", snapshot, Field(snapshot.performance, &PerformanceSnapshot::diagnosticStatus), FormatString)
    }));
    return tab;
}

} // namespace

std::string_view DashboardTabLabel(const DashboardTab tab) noexcept {
    switch (tab) {
    case DashboardTab::Player: return "PLAYER";
    case DashboardTab::Vehicle: return "VEHICLE";
    case DashboardTab::Weapon: return "WEAPON";
    case DashboardTab::World: return "WORLD";
    case DashboardTab::Performance: return "PERFORMANCE";
    }
    return "UNKNOWN";
}

std::string_view DashboardModeLabel(const DashboardMode mode) noexcept {
    switch (mode) {
    case DashboardMode::Auto: return "AUTO";
    case DashboardMode::Manual: return "MANUAL";
    }
    return "UNKNOWN";
}

std::string_view ValueStatusLabel(const ValueStatus status) noexcept {
    switch (status) {
    case ValueStatus::Available: return "AVAILABLE";
    case ValueStatus::NotAvailable: return "NOT AVAILABLE";
    case ValueStatus::Invalid: return "INVALID";
    case ValueStatus::NotImplemented: return "NOT IMPLEMENTED";
    }
    return "INVALID";
}

DashboardViewModel DashboardPresenter::Build(
    const DashboardController& controller,
    const GameStateSnapshot& snapshot) {
    DashboardViewModel view;
    view.visible = controller.IsVisible();
    view.mode = controller.Mode();
    view.selectedTab = controller.SelectedTab();
    view.snapshotStatus = snapshot.status;
    view.header.brandText = "StreetStats";
    view.header.selectedTabLabel = DashboardTabLabel(view.selectedTab);
    view.header.modeLabel = DashboardModeLabel(view.mode);

    view.tabs = {
        BuildPlayerTab(snapshot),
        BuildVehicleTab(snapshot),
        BuildWeaponTab(snapshot),
        BuildWorldTab(snapshot),
        BuildPerformanceTab(snapshot)
    };

    for (std::size_t index = 0; index < kTabs.size(); ++index) {
        view.navigation[index] = TabNavigationViewModel{
            kTabs[index],
            std::string(DashboardTabLabel(kTabs[index])),
            index,
            kTabs[index] == view.selectedTab
        };
    }

    return view;
}

} // namespace StreetStats
