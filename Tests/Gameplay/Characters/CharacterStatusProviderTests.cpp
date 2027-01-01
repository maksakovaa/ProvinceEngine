#include "../../../Engine/Gameplay/Characters/CharacterStatusProvider.h"

#include <cstdlib>
#include <iostream>
#include <vector>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

void testCollectsConfiguredDerivedStatuses()
{
    CharacterData character;
    character.condition.health = 25;
    character.condition.mood = 80;
    character.needs.food = 10;
    character.needs.water = 18;
    character.needs.energy = 7;

    CharacterStatusProvider provider({
        {"low_health", "health", "Health is low", CharacterStatusMetric::Health,
            std::nullopt, 30, 20},
        {"low_food", "food", "Food is low", CharacterStatusMetric::Food,
            std::nullopt, 12, 10},
        {"low_energy", "energy", "Energy is low", CharacterStatusMetric::Energy,
            std::nullopt, 8, 30},
        {"high_mood", "mood", "Mood is high", CharacterStatusMetric::Mood,
            90, std::nullopt, 40}
    });

    const auto statuses = provider.collect(character);
    const auto visible = statuses.visibleInDisplayOrder();
    require(visible.size() == 3, "only matching configured rules are collected");
    require(visible[0].id == "low_food"
                && visible[1].id == "low_health"
                && visible[2].id == "low_energy",
            "collected statuses use configured display order");
}

void testRangeBoundariesAreInclusive()
{
    CharacterData character;
    character.condition.health = 30;

    CharacterStatusProvider provider({
        {"health_range", "health", "Health within configured range",
            CharacterStatusMetric::Health, 30, 60, 0}
    });

    require(provider.collect(character).contains("health_range"),
            "minimum and maximum boundaries are inclusive");

    character.condition.health = 61;
    require(!provider.collect(character).contains("health_range"),
            "values outside the configured range do not produce status");
}

void testProviderDoesNotConvertActiveEffectsIntoStatuses()
{
    CharacterData character;
    character.activeEffects.push_back({"temporary_bonus", 20, 1});

    CharacterStatusProvider provider({
        {"low_health", "health", "Health is low",
            CharacterStatusMetric::Health, std::nullopt, 20, 0}
    });

    const auto statuses = provider.collect(character);
    require(!statuses.contains("temporary_bonus"),
            "active effects are not copied into derived statuses");
}

void testEmptyRuleMetadataIsIgnored()
{
    CharacterData character;
    character.condition.health = 10;

    CharacterStatusProvider provider({
        {"", "health", "Missing id", CharacterStatusMetric::Health,
            std::nullopt, 20, 0},
        {"missing_tooltip", "health", "", CharacterStatusMetric::Health,
            std::nullopt, 20, 1}
    });

    require(provider.collect(character).all().empty(),
            "rules without stable id or tooltip are ignored");
}
}

int main()
{
    testCollectsConfiguredDerivedStatuses();
    testRangeBoundariesAreInclusive();
    testProviderDoesNotConvertActiveEffectsIntoStatuses();
    testEmptyRuleMetadataIsIgnored();
    std::cout << "All CharacterStatusProvider tests passed\n";
    return 0;
}
