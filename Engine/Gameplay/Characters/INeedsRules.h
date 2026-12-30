#pragma once

#include "../../Core/GameState/CharacterData.h"

// Game-specific rules for needs, condition effects and normalization.
// The implementation must preserve the order of operations from the source game.
class INeedsRules
{
public:
    virtual ~INeedsRules() = default;

    // Apply effects that the source game evaluates once before its hourly loop
    // (for example, pregnancy recalculation when at least one hour elapsed).
    virtual void applyBeforeHours(CharacterData& character) = 0;

    // Apply exactly one in-game hour. Thresholds may be crossed between hours.
    virtual void applyHourly(CharacterData& character) = 0;

    // Apply threshold consequences and normalize values after the hourly loop.
    virtual void applyConsequences(CharacterData& character) = 0;
};
