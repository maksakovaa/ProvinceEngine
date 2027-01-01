#include "CharacterStatusProvider.h"

#include <utility>

CharacterStatusProvider::CharacterStatusProvider(
    std::vector<CharacterStatusRule> rules)
    : m_rules(std::move(rules))
{
}

CharacterStatusList CharacterStatusProvider::collect(
    const CharacterData& character) const
{
    CharacterStatusList result;
    for (const auto& rule : m_rules)
    {
        if (rule.id.empty() || rule.tooltip.empty())
            continue;

        const int value = valueFor(character, rule.metric);
        if (rule.minimumInclusive && value < *rule.minimumInclusive)
            continue;
        if (rule.maximumInclusive && value > *rule.maximumInclusive)
            continue;

        result.add({
            rule.id,
            rule.icon,
            rule.tooltip,
            rule.order,
            true
        });
    }
    return result;
}

int CharacterStatusProvider::valueFor(
    const CharacterData& character,
    CharacterStatusMetric metric) noexcept
{
    switch (metric)
    {
    case CharacterStatusMetric::Health:
        return character.condition.health;
    case CharacterStatusMetric::Mood:
        return character.condition.mood;
    case CharacterStatusMetric::Food:
        return character.needs.food;
    case CharacterStatusMetric::Water:
        return character.needs.water;
    case CharacterStatusMetric::Energy:
        return character.needs.energy;
    }
    return 0;
}
