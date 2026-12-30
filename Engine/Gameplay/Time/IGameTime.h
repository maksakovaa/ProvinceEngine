#pragma once

#include "../../Core/GameState/CharacterData.h"

class IGameTime
{
public:
    virtual ~IGameTime() = default;

    virtual int dayNumber() const noexcept = 0;
    virtual int minuteOfDay() const noexcept = 0;

    // Advances game time and processes each crossed hour for this character.
    virtual bool advanceMinutes(int minutes, CharacterData& character) = 0;
};
