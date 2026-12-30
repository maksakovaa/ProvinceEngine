#include "ProvinceNeedsRules.h"

#include <algorithm>
#include <limits>

namespace
{
int addSaturated(int value, int amount) noexcept
{
    if (amount > 0 && value > std::numeric_limits<int>::max() - amount)
        return std::numeric_limits<int>::max();

    if (amount < 0 && value < std::numeric_limits<int>::min() - amount)
        return std::numeric_limits<int>::min();

    return value + amount;
}

void clampNeeds(CharacterData& character) noexcept
{
    character.needs.food = std::clamp(character.needs.food, 0, 24);
    character.needs.water = std::clamp(character.needs.water, 0, 24);
    character.needs.energy = std::clamp(character.needs.energy, 0, 24);
}
}

void ProvinceNeedsRules::applyBeforeHours(CharacterData& character)
{
    // The QSP performs pregnancy.recalc here when pregnancy is active.
    // The engine does not model pregnancy yet, so there is no corresponding
    // persistent state to evaluate. Keep this phase for the correct ordering.
    (void)character;
}

void ProvinceNeedsRules::applyHourly(CharacterData& character)
{
    auto& needs = character.needs;
    auto& progress = character.needsProgress;
    auto& condition = character.condition;

    // Match the source order: sleep-deprivation penalties precede food checks.
    if (progress.noSleepTime > 0)
    {
        condition.mood = addSaturated(condition.mood, -5);
        condition.health = addSaturated(condition.health, -2);
    }

    // The hunger check happens before food is reduced.
    if (needs.food < 8)
    {
        condition.mood = addSaturated(condition.mood, -2);
        progress.hungryTime = addSaturated(progress.hungryTime, 1);
    }

    if (needs.food >= 24)
        progress.hungryTime = 0;

    needs.food = addSaturated(needs.food, -1);

    // The thirst check happens after water is reduced.
    needs.water = addSaturated(needs.water, -1);
    if (needs.water < 8)
        condition.mood = addSaturated(condition.mood, -2);

    // In the source game, energy decreases only while InSleep == 0.
    if (!character.rest.isSleeping)
        needs.energy = addSaturated(needs.energy, -1);
}

void ProvinceNeedsRules::applyConsequences(CharacterData& character)
{
    auto& needs = character.needs;
    auto& progress = character.needsProgress;
    auto& condition = character.condition;

    // The source checks energy only once after the complete hourly loop.
    if (needs.energy < 0)
    {
        progress.noSleepTime = addSaturated(progress.noSleepTime, 1);
        needs.energy = 0;
        condition.mood = addSaturated(condition.mood, -5);
    }

    if (needs.energy > 24)
        needs.energy = 24;

    if (needs.food < 0)
    {
        needs.food = 0;
        condition.health = addSaturated(condition.health, -1);
    }

    if (needs.water < 0)
    {
        needs.water = 1;
        condition.health = addSaturated(condition.health, -1);
    }

    if (condition.mood < 0)
        condition.mood = 0;

    // Equivalent to the source game's final checker ranges.
    clampNeeds(character);
    condition.health = std::clamp(condition.health, 0, 100);
    condition.mood = std::clamp(condition.mood, 0, 100);
}
