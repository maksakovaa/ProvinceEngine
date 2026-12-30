#pragma once

#include "ICharacterManagement.h"
#include "ICharacters.h"
#include "ICharacterRegistry.h"
#include "CharacterRelationshipsRepository.h"

// Coordinates the lifecycle of a character and its relationship record.
// The repositories remain independent and do not call each other.
class CharacterCoordinator final : public ICharacterManagement
{
public:
    CharacterCoordinator(
        ICharacters& characters,
        ICharacterRegistry& characterRegistry,
        CharacterRelationshipsRepository& relationships) noexcept;

    bool registerCharacter(CharacterData character) override;
    bool removeCharacter(std::string_view characterId) override;

private:
    ICharacters& m_characters;
    ICharacterRegistry& m_characterRegistry;
    CharacterRelationshipsRepository& m_relationships;
};
