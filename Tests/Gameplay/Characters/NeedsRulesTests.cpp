#include "Engine/Gameplay/Characters/NeedsTimeProcessor.h"
#include "Engine/Gameplay/Characters/ProvinceNeedsRules.h"
#include "Engine/Gameplay/Time/GameTimeCoordinator.h"
#include "Engine/Gameplay/Time/TimeSystem.h"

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

void testGameTimeCoordinatorCountsCrossedHours()
{
    GameState state;
    state.time.minuteOfDay = 8 * 60;

    TimeSystem time(state.time);
    RecordingRules rules;
    NeedsTimeProcessor processor(rules);
    GameTimeCoordinator gameTime(time, processor);
    CharacterData character;

    require(gameTime.advanceMinutes(30, character));
    require(rules.calls == std::vector<std::string>({"after"}));
    require(gameTime.minuteOfDay() == 8 * 60 + 30);

    rules.calls.clear();
    require(gameTime.advanceMinutes(60, character));
    require(rules.calls == std::vector<std::string>({
        "before", "hour", "after"
    }));

    rules.calls.clear();
    require(gameTime.advanceMinutes(90, character));
    require(rules.calls == std::vector<std::string>({
        "before", "hour", "hour", "after"
    }));
    require(gameTime.minuteOfDay() == 11 * 60);

    const int previousDay = gameTime.dayNumber();
    require(!gameTime.advanceMinutes(-1, character));
    require(gameTime.dayNumber() == previousDay);
    require(gameTime.minuteOfDay() == 11 * 60);
}

void testGameTimeCoordinatorHandlesMidnight()
{
    GameState state;
    state.time.minuteOfDay = 23 * 60 + 30;

    TimeSystem time(state.time);
    RecordingRules rules;
    NeedsTimeProcessor processor(rules);
    GameTimeCoordinator gameTime(time, processor);
    CharacterData character;

    require(gameTime.advanceMinutes(60, character));
    require(gameTime.dayNumber() == 2);
    require(gameTime.minuteOfDay() == 30);
    require(rules.calls == std::vector<std::string>({
        "before", "hour", "after"
    }));
}

void testProcessorRunsConsequencesWithoutElapsedHours()
{
    RecordingRules rules;
    NeedsTimeProcessor processor(rules);
    CharacterData character;

    processor.processHours(character, 0);

    const std::vector<std::string> expected{"after"};
    require(rules.calls == expected);
}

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
    testGameTimeCoordinatorCountsCrossedHours();
    testGameTimeCoordinatorHandlesMidnight();
    testProcessorRunsConsequencesWithoutElapsedHours();
    testProcessorPhaseOrder();
}
