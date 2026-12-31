#include "WorldSaveSerializer.h"

#include <nlohmann/json.hpp>

#include <string>
#include <utility>

std::string_view WorldSaveSerializer::sectionId() const noexcept
{
    return "world";
}

std::uint32_t WorldSaveSerializer::schemaVersion() const noexcept
{
    return 1;
}

bool WorldSaveSerializer::required() const noexcept
{
    return true;
}

bool WorldSaveSerializer::serialize(
    const GameState& state,
    SaveValue& value,
    SaveError& error) const
{
    value = {
        {"currentLocationId", state.world.currentLocationId}
    };
    error = {};
    return true;
}

bool WorldSaveSerializer::deserialize(
    const SaveValue& value,
    GameState& state,
    SaveError& error) const
{
    if (!value.is_object()
        || !value.contains("currentLocationId")
        || !value.at("currentLocationId").is_string())
    {
        error = {
            SaveErrorCode::SectionDeserializationFailed,
            "world",
            "world.currentLocationId",
            "Expected currentLocationId to be a string"
        };
        return false;
    }

    std::string currentLocationId;
    try
    {
        currentLocationId = value.at("currentLocationId").get<std::string>();
    }
    catch (const nlohmann::json::exception&)
    {
        error = {
            SaveErrorCode::SectionDeserializationFailed,
            "world",
            "world.currentLocationId",
            "Could not read currentLocationId"
        };
        return false;
    }

    state.world.currentLocationId = std::move(currentLocationId);
    error = {};
    return true;
}
