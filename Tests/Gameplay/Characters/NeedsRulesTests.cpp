#include "../../Engine/Gameplay/Characters/NeedsTimeProcessor.h"
#include "../../Engine/Gameplay/Characters/ProvinceNeedsRules.h"

#include <cassert>
#include <string>
#include <vector>

namespace
{
void testHourlyThresholdOrder()
{
    ProvinceNeedsRules rules;
    CharacterData character;

    character.needs.food = 8;
    character.needs.water = 9;
    character.needs.energy = 24;

    rules.applyHourly(character);

    assert(character.needs.food == 7);
    assert(character.needs.water == 8);
    assert(character.condition.mood == 100);
    assert(character.needsProgress.hungryTime == 0);

    rules.applyHourly(character);

    assert(character.needs.food == 6);
    assert(character.needs.water == 7);
    assert(character.condition.mood == 96);
    assert(character.needsProgress.hungryTime == 1);
}

void testSleepPreventsEnergyDrain()
{
    ProvinceNeedsRules rules;
    CharacterData character;
    character.rest.isSleeping = true;
    character.needs.energy = 10;

    rules.applyHourly(character);

    assert(character.needs.energy == 10);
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

    assert(character.needs.food == 21);
    assert(character.needs.water == 21);
    assert(character.needs.energy == 0);
    // Energy crossed below zero during the loop, but 3_otherwise runs once.
    assert(character.needsProgress.noSleepTime == 1);
    assert(character.condition.mood == 95);
}

void testExistingSleepDeprivationPenaltyIsHourly()
{
    ProvinceNeedsRules rules;
    CharacterData character;

    character.needsProgress.noSleepTime = 2;
    character.needs.energy = 10;

    rules.applyHourly(character);
    rules.applyHourly(character);

    assert(character.condition.mood == 90);
    assert(character.condition.health == 96);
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

    assert(character.needs.food == 0);
    assert(character.needs.water == 1);
    assert(character.needs.energy == 0);
    assert(character.needsProgress.noSleepTime == 1);
    assert(character.condition.health == 48);
    assert(character.condition.mood == 0);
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
    assert(rules.calls == expected);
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
