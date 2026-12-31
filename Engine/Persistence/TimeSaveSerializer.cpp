#include "TimeSaveSerializer.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <limits>

namespace
{
bool readInt(
    const SaveValue& object,
    const char* key,
    int& output)
{
    if (!object.contains(key))
        return false;

    const SaveValue& value = object.at(key);
    if (value.is_number_integer())
    {
        const auto number = value.get<std::int64_t>();
        if (number < std::numeric_limits<int>::min()
            || number > std::numeric_limits<int>::max())
            return false;

        output = static_cast<int>(number);
        return true;
    }

    if (value.is_number_unsigned())
    {
        const auto number = value.get<std::uint64_t>();
        if (number > static_cast<std::uint64_t>(
                std::numeric_limits<int>::max()))
            return false;

        output = static_cast<int>(number);
        return true;
    }

    return false;
}
}

std::string_view TimeSaveSerializer::sectionId() const noexcept
{
    return "time";
}

std::uint32_t TimeSaveSerializer::schemaVersion() const noexcept
{
    return 1;
}

bool TimeSaveSerializer::required() const noexcept
{
    return true;
}

bool TimeSaveSerializer::serialize(
    const GameState& state,
    SaveValue& value,
    SaveError& error) const
{
    value = {
        {"dayNumber", state.time.dayNumber},
        {"minuteOfDay", state.time.minuteOfDay}
    };
    error = {};
    return true;
}

bool TimeSaveSerializer::deserialize(
    const SaveValue& value,
    GameState& state,
    SaveError& error) const
{
    int dayNumber = 0;
    int minuteOfDay = 0;

    if (!value.is_object()
        || !readInt(value, "dayNumber", dayNumber)
        || !readInt(value, "minuteOfDay", minuteOfDay)
        || dayNumber < 1
        || minuteOfDay < 0
        || minuteOfDay >= 1440)
    {
        error = {
            SaveErrorCode::SectionDeserializationFailed,
            "time",
            "time",
            "Expected dayNumber >= 1 and minuteOfDay in [0, 1439]"
        };
        return false;
    }

    state.time.dayNumber = dayNumber;
    state.time.minuteOfDay = minuteOfDay;
    error = {};
    return true;
}
