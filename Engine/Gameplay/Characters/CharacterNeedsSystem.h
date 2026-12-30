#pragma once

#include "ICharacters.h"

#include <string_view>

// Applies changes to a character's persistent needs.
// Game-specific rates, limits and time-based rules belong to higher-level gameplay logic.
class CharacterNeedsSystem final
{
public:
    explicit CharacterNeedsSystem(ICharacters& characters) noexcept;

    bool changeFood(std::string_view characterId, int amount);
    bool changeWater(std::string_view characterId, int amount);
    bool changeEnergy(std::string_view characterId, int amount);

private:
    ICharacters& m_characters;
};
