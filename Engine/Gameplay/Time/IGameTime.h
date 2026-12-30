#pragma once

#include "../../Core/GameState/CharacterData.h"

class IGameTime
{
public:
    virtual ~IGameTime() = default;

    virtual int dayNumber() const noexcept = 0;
    virtual int minuteOfDay() const noexcept = 0;

    // Advances game time, processes crossed hours, then runs the post-update
    // needs consequences/normalization for this character even if no full
    // hour boundary was crossed.
    virtual bool advanceMinutes(int minutes, CharacterData& character) = 0;
};
