#include "CharacterNeedsSystem.h"

#include <limits>

namespace
{
bool applyChange(int& value, int amount) noexcept
{
    if ((amount > 0 && value > std::numeric_limits<int>::max() - amount) ||
        (amount < 0 && value < std::numeric_limits<int>::min() - amount))
    {
        return false;
    }

    value += amount;
    return true;
}
}

CharacterNeedsSystem::CharacterNeedsSystem(ICharacters& characters) noexcept
    : m_characters(characters)
{
}

bool CharacterNeedsSystem::changeFood(std::string_view characterId, int amount)
{
    CharacterData* character = m_characters.find(characterId);
    return character && applyChange(character->needs.food, amount);
}

bool CharacterNeedsSystem::changeWater(std::string_view characterId, int amount)
{
    CharacterData* character = m_characters.find(characterId);
    return character && applyChange(character->needs.water, amount);
}

bool CharacterNeedsSystem::changeEnergy(std::string_view characterId, int amount)
{
    CharacterData* character = m_characters.find(characterId);
    return character && applyChange(character->needs.energy, amount);
}
