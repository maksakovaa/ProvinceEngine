#include "CharacterRelationshipsSystem.h"

#include <limits>
#include <string>

CharacterRelationshipsSystem::CharacterRelationshipsSystem(
    ICharacters& characters,
    CharacterRelationshipsRepository& relationships) noexcept
    : m_characters(characters)
    , m_relationships(relationships)
{
}

RelationshipOperationResult CharacterRelationshipsSystem::validateIds(
    std::string_view characterId,
    std::string_view valueId) const noexcept
{
    if (characterId.empty() || valueId.empty())
        return RelationshipOperationResult::InvalidArgument;

    if (!m_characters.find(characterId))
        return RelationshipOperationResult::CharacterNotFound;

    if (!m_relationships.find(characterId))
        return RelationshipOperationResult::RelationshipNotFound;

    return RelationshipOperationResult::Success;
}

RelationshipValueResult CharacterRelationshipsSystem::getValue(
    std::string_view characterId,
    std::string_view valueId) const
{
    const auto validation = validateIds(characterId, valueId);
    if (validation != RelationshipOperationResult::Success)
        return {validation, 0};

    const auto* relationship = m_relationships.find(characterId);
    const auto it = relationship->values.find(std::string(valueId));
    if (it == relationship->values.end())
        return {RelationshipOperationResult::ValueNotFound, 0};

    return {RelationshipOperationResult::Success, it->second};
}

bool CharacterRelationshipsSystem::hasValue(
    std::string_view characterId,
    std::string_view valueId) const
{
    if (validateIds(characterId, valueId) != RelationshipOperationResult::Success)
        return false;

    const auto* relationship = m_relationships.find(characterId);
    return relationship->values.find(std::string(valueId)) != relationship->values.end();
}

RelationshipOperationResult CharacterRelationshipsSystem::setValue(
    std::string_view characterId,
    std::string_view valueId,
    int value)
{
    const auto validation = validateIds(characterId, valueId);
    if (validation != RelationshipOperationResult::Success)
        return validation;

    auto* relationship = m_relationships.find(characterId);
    relationship->values.insert_or_assign(std::string(valueId), value);
    return RelationshipOperationResult::Success;
}

RelationshipOperationResult CharacterRelationshipsSystem::changeValue(
    std::string_view characterId,
    std::string_view valueId,
    int amount)
{
    const auto validation = validateIds(characterId, valueId);
    if (validation != RelationshipOperationResult::Success)
        return validation;

    auto* relationship = m_relationships.find(characterId);
    const auto it = relationship->values.find(std::string(valueId));
    if (it == relationship->values.end())
        return RelationshipOperationResult::ValueNotFound;

    const int current = it->second;
    if ((amount > 0 && current > std::numeric_limits<int>::max() - amount)
        || (amount < 0 && current < std::numeric_limits<int>::min() - amount))
    {
        return RelationshipOperationResult::ValueOverflow;
    }

    it->second += amount;
    return RelationshipOperationResult::Success;
}

RelationshipOperationResult CharacterRelationshipsSystem::removeValue(
    std::string_view characterId,
    std::string_view valueId)
{
    const auto validation = validateIds(characterId, valueId);
    if (validation != RelationshipOperationResult::Success)
        return validation;

    auto* relationship = m_relationships.find(characterId);
    const auto it = relationship->values.find(std::string(valueId));
    if (it == relationship->values.end())
        return RelationshipOperationResult::ValueNotFound;

    relationship->values.erase(it);
    return RelationshipOperationResult::Success;
}
