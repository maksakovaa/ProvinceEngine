#include "CharacterCoordinator.h"

#include <string>
#include <utility>

CharacterCoordinator::CharacterCoordinator(
    ICharacters& characters,
    ICharacterRegistry& characterRegistry,
    CharacterRelationshipsRepository& relationships) noexcept
    : m_characters(characters)
    , m_characterRegistry(characterRegistry)
    , m_relationships(relationships)
{
}

bool CharacterCoordinator::registerCharacter(CharacterData character)
{
    // Keep an independent key: character is moved into the registry below.
    const std::string characterId = character.identity.id;

    if (characterId.empty())
        return false;

    // Reject inconsistent pre-existing state instead of adopting an old
    // relationship record for a newly registered character.
    if (m_characters.find(characterId) || m_relationships.find(characterId))
        return false;

    if (!m_relationships.add(characterId))
        return false;

    try
    {
        if (m_characterRegistry.add(std::move(character)))
            return true;
    }
    catch (...)
    {
        m_relationships.remove(characterId);
        throw;
    }

    m_relationships.remove(characterId);
    return false;
}

bool CharacterCoordinator::removeCharacter(std::string_view characterIdView)
{
    if (characterIdView.empty())
        return false;

    const std::string characterId(characterIdView);

    // Refuse to partially mutate state if either side of the invariant is
    // already missing. The engine currently mutates GameState on one thread.
    if (!m_characters.find(characterId) || !m_relationships.find(characterId))
        return false;

    if (!m_characterRegistry.remove(characterId))
        return false;

    // Both records were verified immediately above; removal uses the same
    // existing string key and does not allocate another key copy.
    return m_relationships.remove(characterId);
}
