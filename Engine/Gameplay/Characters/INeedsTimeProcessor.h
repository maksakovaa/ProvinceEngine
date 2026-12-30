#pragma once

#include "../../Core/GameState/CharacterData.h"

class INeedsTimeProcessor
{
public:
    virtual ~INeedsTimeProcessor() = default;

    // Apply each elapsed in-game hour in chronological order. After the
    // hourly loop, always run threshold consequences and normalization,
    // including when hours == 0 (the source game's stat update does this).
    // Implementations must not multiply one-hour changes by the hour count:
    // thresholds can be crossed between individual hours.
    virtual void processHours(CharacterData& character, int hours) = 0;
};
