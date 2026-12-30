#include "Engine/Gameplay/Characters/NeedsTimeProcessor.h"
#include "Engine/Gameplay/Characters/ProvinceNeedsRules.h"

#include <cstdlib>
#include <string>
#include <vector>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

void testHourlyThresholdOrder()
{
    ProvinceNeedsRules rules;
    CharacterData character;

    character.needs.food = 8;
    character.needs.water = 9;
    character.needs.energy = 24;

    rules.applyHourly(character);

    require(character.needs.food == 7);
    require(character.needs.water == 8);
    require(character.condition.mood == 100);
    require(character.needsProgress.hungryTime == 0);

    rules.applyHourly(character);

    require(character.needs.food == 6);
    require(character.needs.water == 7);
    require(character.condition.mood == 96);
    require(character.needsProgress.hungryTime == 1);
}

void testSleepPreventsEnergyDrain()
{
    ProvinceNeedsRules rules;
    CharacterData character;
    character.rest.isSleeping = true;
    character.needs.energy = 10;

    rules.applyHourly(character);

    require(character.needs.energy == 10);
}

void testConsequencesRunOnceAfterSeveralHours()
{
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharacterData character;

    character.needs.food = 24;
    character.needs.water = 24;
    character.needs.energy = 1;

    processor.processHours(character, 3);

    require(character.needs.food == 21);
    require(character.needs.water == 21);
    require(character.needs.energy == 0);
    // Energy crossed below zero during the loop, but 3_otherwise runs once.
    require(character.needsProgress.noSleepTime == 1);
    require(character.condition.mood == 95);
}

void testExistingSleepDeprivationPenaltyIsHourly()
{
    ProvinceNeedsRules rules;
    CharacterData character;

    character.needsProgress.noSleepTime = 2;
    character.needs.energy = 10;

    rules.applyHourly(character);
    rules.applyHourly(character);

    require(character.condition.mood == 90);
    require(character.condition.health == 96);
}

void testNegativeNeedsConsequences()
{
    ProvinceNeedsRules rules;
    CharacterData character;

    character.needs.food = -1;
    character.needs.water = -1;
    character.needs.energy = -1;
    character.condition.health = 50;
    character.condition.mood = -10;

    rules.applyConsequences(character);

    require(character.needs.food == 0);
    require(character.needs.water == 1);
    require(character.needs.energy == 0);
    require(character.needsProgress.noSleepTime == 1);
    require(character.condition.health == 48);
    require(character.condition.mood == 0);
}

class RecordingRules final : public INeedsRules
{
public:
    void applyBeforeHours(CharacterData&) override { calls.push_back("before"); }
    void applyHourly(CharacterData&) override { calls.push_back("hour"); }
    void applyConsequences(CharacterData&) override { calls.push_back("after"); }

    std::vector<std::string> calls;
};

void testProcessorPhaseOrder()
{
    RecordingRules rules;
    NeedsTimeProcessor processor(rules);
    CharacterData character;

    processor.processHours(character, 3);

    const std::vector<std::string> expected{
        "before", "hour", "hour", "hour", "after"
    };
    require(rules.calls == expected);
}
}

int main()
{
    testHourlyThresholdOrder();
    testSleepPreventsEnergyDrain();
    testConsequencesRunOnceAfterSeveralHours();
    testExistingSleepDeprivationPenaltyIsHourly();
    testNegativeNeedsConsequences();
    testProcessorPhaseOrder();
}
