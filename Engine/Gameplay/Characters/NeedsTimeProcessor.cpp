#include "NeedsTimeProcessor.h"

NeedsTimeProcessor::NeedsTimeProcessor(INeedsRules& rules) noexcept
    : m_rules(rules)
{
}

void NeedsTimeProcessor::processHours(CharacterData& character, int hours)
{
    if (hours <= 0)
        return;

    // The source game performs some recalculations once before entering
    // the loop, regardless of how many complete hours are processed.
    m_rules.applyBeforeHours(character);

    for (int hour = 0; hour < hours; ++hour)
        m_rules.applyHourly(character);

    // Threshold consequences and normalization run once after the loop.
    m_rules.applyConsequences(character);
}
