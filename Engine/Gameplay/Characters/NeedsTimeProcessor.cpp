#include "NeedsTimeProcessor.h"

NeedsTimeProcessor::NeedsTimeProcessor(INeedsRules& rules) noexcept
    : m_rules(rules)
{
}

void NeedsTimeProcessor::processHours(CharacterData& character, int hours)
{
    if (hours <= 0)
        return;

    for (int hour = 0; hour < hours; ++hour)
        m_rules.applyHourly(character);

    // In the original flow, threshold consequences and value normalization
    // run after the hourly loop, not after every individual hour.
    m_rules.applyConsequences(character);
}
