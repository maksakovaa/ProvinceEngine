#pragma once

#include "ICharacters.h"
#include "ICharacterNeedsSystem.h"

#include <string_view>

// Applies changes to a character's persistent needs.
// Game-specific rates, limits and time-based rules belong to higher-level gameplay logic.
class CharacterNeedsSystem final : public ICharacterNeedsSystem
{
public:
    explicit CharacterNeedsSystem(ICharacters& characters) noexcept;

    bool changeFood(std::string_view characterId, int amount) override;
    bool changeWater(std::string_view characterId, int amount) override;
    bool changeEnergy(std::string_view characterId, int amount) override;

private:
    ICharacters& m_characters;
};
