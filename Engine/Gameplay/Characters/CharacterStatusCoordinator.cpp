#include "CharacterStatusCoordinator.h"

CharacterStatusList CharacterStatusCoordinator::collect(
    const CharacterData& character) const
{
    CharacterStatusList result = m_generalStatuses.collect(character);

    // Clothing-specific metadata has precedence for a shared status ID.
    // CharacterStatusList::add replaces an existing entry with the same ID,
    // keeping the combined result unique and deterministic.
    const auto clothing = m_clothingStatuses.collect(character);
    for (const auto& status : clothing.all())
        result.add(status);

    return result;
}
