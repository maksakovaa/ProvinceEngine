#pragma once

#include "../../Core/GameState/CharacterData.h"

class INeedsTimeProcessor
{
public:
    virtual ~INeedsTimeProcessor() = default;

    // Process every elapsed game hour in chronological order.
    // Implementations must not multiply one-hour changes by the hour count:
    // thresholds can be crossed between individual hours.
    virtual void processHours(CharacterData& character, int hours) = 0;
};
