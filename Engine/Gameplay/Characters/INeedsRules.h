#pragma once

#include "../../Core/GameState/CharacterData.h"

// Game-specific rules for needs, condition effects and normalization.
// The implementation must preserve the order of operations from the source game.
class INeedsRules
{
public:
    virtual ~INeedsRules() = default;

    // Apply one in-game hour. Sleeping state and progress counters are read
    // from CharacterData; this method may also update condition values.
    virtual void applyHourly(CharacterData& character) = 0;

    // Apply threshold consequences and normalize values after hourly changes.
    virtual void applyConsequences(CharacterData& character) = 0;
};
