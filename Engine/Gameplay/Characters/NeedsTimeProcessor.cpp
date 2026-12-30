#include "NeedsTimeProcessor.h"

NeedsTimeProcessor::NeedsTimeProcessor(INeedsRules& rules) noexcept
    : m_rules(rules)
{
}

void NeedsTimeProcessor::processHours(CharacterData& character, int hours)
{
    if (hours > 0)
    {
        // This phase runs once before the hourly loop, not once per hour.
        m_rules.applyBeforeHours(character);

        for (int hour = 0; hour < hours; ++hour)
            m_rules.applyHourly(character);
    }

    // The source stat flow always runs 3_otherwise and 4_calc_ending,
    // even when no complete in-game hour has elapsed.
    m_rules.applyConsequences(character);
}
