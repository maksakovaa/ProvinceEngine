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
    const std::string& characterId = character.identity.id;

    if (characterId.empty())
        return false;

    // Reject inconsistent pre-existing state instead of silently adopting
    // an old relationship record for a newly registered character.
    if (m_characters.find(characterId) || m_relationships.find(characterId))
        return false;

    // Create the relationship record first. If character insertion fails,
    // remove the just-created record so the two stores remain consistent.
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

    // Materialize the ID once. The same key is used for both stores.
    const std::string characterId(characterIdView);

    // A missing counterpart means the invariant is already broken.
    // Do not partially mutate either store in that case.
    if (!m_characters.find(characterId) || !m_relationships.find(characterId))
        return false;

    // In the single-threaded game-state model, both records have been
    // validated and erasing these existing keys is the commit operation.
    if (!m_characterRegistry.remove(characterId))
        return false;

    return m_relationships.remove(characterId);
}
