#pragma once

#include <string_view>

// Contract for changing a character's persistent needs.
class ICharacterNeedsSystem
{
public:
    virtual ~ICharacterNeedsSystem() = default;

    virtual bool changeFood(std::string_view characterId, int amount) = 0;
    virtual bool changeWater(std::string_view characterId, int amount) = 0;
    virtual bool changeEnergy(std::string_view characterId, int amount) = 0;
};
