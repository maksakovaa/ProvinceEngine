#include "CharacterRelationshipsSaveSerializer.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>

namespace
{
bool readInt(const SaveValue& value, int& output)
{
    if (value.is_number_unsigned())
    {
        const auto number = value.get<std::uint64_t>();
        if (number > static_cast<std::uint64_t>(
                std::numeric_limits<int>::max()))
            return false;

        output = static_cast<int>(number);
        return true;
    }

    if (value.is_number_integer())
    {
        const auto number = value.get<std::int64_t>();
        if (number < std::numeric_limits<int>::min()
            || number > std::numeric_limits<int>::max())
            return false;

        output = static_cast<int>(number);
        return true;
    }

    return false;
}

SaveError invalidRelationships(
    const std::string& path,
    const std::string& message)
{
    return {
        SaveErrorCode::SectionDeserializationFailed,
        "characterRelationships",
        path,
        message
    };
}
}

std::string_view CharacterRelationshipsSaveSerializer::sectionId() const noexcept
{
    return "characterRelationships";
}

std::uint32_t CharacterRelationshipsSaveSerializer::schemaVersion() const noexcept
{
    return 1;
}

bool CharacterRelationshipsSaveSerializer::required() const noexcept
{
    return true;
}

bool CharacterRelationshipsSaveSerializer::serialize(
    const GameState& state,
    SaveValue& value,
    SaveError& error) const
{
    SaveValue serialized = SaveValue::object();

    for (const auto& [characterId, relationship] :
         state.characterRelationships.byCharacterId)
    {
        SaveValue metrics = SaveValue::object();

        for (const auto& [metricId, metricValue] : relationship.values)
            metrics[metricId] = metricValue;

        serialized[characterId] = std::move(metrics);
    }

    value = std::move(serialized);
    error = {};
    return true;
}

bool CharacterRelationshipsSaveSerializer::deserialize(
    const SaveValue& value,
    GameState& state,
    SaveError& error) const
{
    if (!value.is_object())
    {
        error = invalidRelationships(
            "characterRelationships",
            "Expected an object keyed by character ID");
        return false;
    }

    std::unordered_map<std::string, CharacterRelationshipData> parsed;
    parsed.reserve(value.size());

    for (auto characterIt = value.begin(); characterIt != value.end(); ++characterIt)
    {
        if (!characterIt.value().is_object())
        {
            error = invalidRelationships(
                "characterRelationships." + characterIt.key(),
                "Expected an object of relationship metrics");
            return false;
        }

        CharacterRelationshipData relationship;
        relationship.values.reserve(characterIt.value().size());

        for (auto metricIt = characterIt.value().begin();
             metricIt != characterIt.value().end();
             ++metricIt)
        {
            int metricValue = 0;
            if (!readInt(metricIt.value(), metricValue))
            {
                error = invalidRelationships(
                    "characterRelationships." + characterIt.key()
                        + "." + metricIt.key(),
                    "Expected an integer relationship value in int range");
                return false;
            }

            relationship.values.emplace(metricIt.key(), metricValue);
        }

        parsed.emplace(characterIt.key(), std::move(relationship));
    }

    state.characterRelationships.byCharacterId.swap(parsed);
    error = {};
    return true;
}
