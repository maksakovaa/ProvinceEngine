#include "GameContextChoiceConditionValueProvider.h"

#include "../../Core/GameState/CharacterData.h"

#include <string_view>

namespace
{
bool startsWith(std::string_view value, std::string_view prefix) noexcept
{
    return value.size() >= prefix.size()
        && value.substr(0, prefix.size()) == prefix;
}

bool splitCharacterPath(
    std::string_view value,
    std::string_view& characterId,
    std::string_view& property) noexcept
{
    constexpr std::string_view prefix = "character/";
    if (!startsWith(value, prefix))
        return false;

    value.remove_prefix(prefix.size());
    const auto separator = value.find('/');
    if (separator == std::string_view::npos || separator == 0
        || separator + 1 >= value.size())
        return false;

    characterId = value.substr(0, separator);
    property = value.substr(separator + 1);
    return true;
}

const CharacterData* findCharacter(
    const GameContext& context,
    std::string_view id) noexcept
{
    return context.characters().find(id);
}
}

std::optional<double> GameContextChoiceConditionValueProvider::readNumber(
    const ChoiceAvailabilityQuery&,
    std::string_view valueId) const noexcept
{
    if (valueId == "time/day_number")
        return static_cast<double>(m_context.time().dayNumber());

    if (valueId == "time/minute_of_day")
        return static_cast<double>(m_context.time().minuteOfDay());

    std::string_view characterId;
    std::string_view property;
    if (!splitCharacterPath(valueId, characterId, property))
        return std::nullopt;

    const CharacterData* character = findCharacter(m_context, characterId);
    if (!character)
        return std::nullopt;

    if (property == "needs/food")
        return static_cast<double>(character->needs.food);
    if (property == "needs/water")
        return static_cast<double>(character->needs.water);
    if (property == "needs/energy")
        return static_cast<double>(character->needs.energy);
    if (property == "condition/health")
        return static_cast<double>(character->condition.health);
    if (property == "condition/mood")
        return static_cast<double>(character->condition.mood);

    constexpr std::string_view attributePrefix = "attributes/";
    if (startsWith(property, attributePrefix))
    {
        const auto id = property.substr(attributePrefix.size());
        if (id.empty())
            return std::nullopt;
        const auto found = character->attributes.values.find(std::string(id));
        if (found == character->attributes.values.end())
            return std::nullopt;
        return static_cast<double>(found->second);
    }

    constexpr std::string_view relationshipPrefix = "relationships/";
    if (startsWith(property, relationshipPrefix))
    {
        const auto id = property.substr(relationshipPrefix.size());
        if (id.empty())
            return std::nullopt;
        const auto result = m_context.characterRelationships().getValue(
            characterId, id);
        if (result.result != RelationshipOperationResult::Success)
            return std::nullopt;
        return static_cast<double>(result.value);
    }

    return std::nullopt;
}

std::optional<bool> GameContextChoiceConditionValueProvider::readFlag(
    const ChoiceAvailabilityQuery&,
    std::string_view valueId) const noexcept
{
    constexpr std::string_view locationPrefix = "world/location/";
    if (startsWith(valueId, locationPrefix))
    {
        const auto expected = valueId.substr(locationPrefix.size());
        if (expected.empty())
            return std::nullopt;
        return m_context.world().currentLocationId() == expected;
    }

    std::string_view characterId;
    std::string_view property;
    if (!splitCharacterPath(valueId, characterId, property))
        return std::nullopt;

    const CharacterData* character = findCharacter(m_context, characterId);
    if (!character)
        return std::nullopt;

    if (property == "rest/sleeping")
        return character->rest.isSleeping;

    return std::nullopt;
}
