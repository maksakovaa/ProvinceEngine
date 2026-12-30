#pragma once

#include "ICharacterRelationshipsSystem.h"
#include "ICharacters.h"
#include "CharacterRelationshipsRepository.h"

class CharacterRelationshipsSystem final : public ICharacterRelationshipsSystem
{
public:
    CharacterRelationshipsSystem(
        ICharacters& characters,
        CharacterRelationshipsRepository& relationships) noexcept;

    RelationshipValueResult getValue(
        std::string_view characterId,
        std::string_view valueId) const override;

    bool hasValue(
        std::string_view characterId,
        std::string_view valueId) const override;

    RelationshipOperationResult setValue(
        std::string_view characterId,
        std::string_view valueId,
        int value) override;

    RelationshipOperationResult changeValue(
        std::string_view characterId,
        std::string_view valueId,
        int amount) override;

    RelationshipOperationResult removeValue(
        std::string_view characterId,
        std::string_view valueId) override;

private:
    RelationshipOperationResult validateIds(
        std::string_view characterId,
        std::string_view valueId) const noexcept;

    ICharacters& m_characters;
    CharacterRelationshipsRepository& m_relationships;
};
