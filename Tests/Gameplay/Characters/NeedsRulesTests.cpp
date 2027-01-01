#include "Engine/Gameplay/Characters/NeedsTimeProcessor.h"
#include "Engine/Gameplay/Characters/CharacterEffectsSystem.h"
#include "Engine/Gameplay/Characters/CharacterRepository.h"
#include "Engine/Gameplay/Characters/ProvinceNeedsRules.h"
#include "Engine/Gameplay/Characters/ProvinceRestSystem.h"
#include "Engine/Gameplay/Time/GameTimeCoordinator.h"
#include "Engine/Gameplay/Time/TimeSystem.h"

#include <cstdlib>
#include <limits>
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
    CharactersState charactersState;
    CharacterRepository characters(charactersState);
    CharacterData registeredCharacter;
    registeredCharacter.identity.id = "hero";
    require(characters.add(registeredCharacter));
    CharacterEffectsSystem effects(characters);
    GameTimeCoordinator gameTime(time, processor, effects);
    CharacterData* character = characters.find("hero");

    require(gameTime.advanceMinutes(30, *character));
    require(rules.calls == std::vector<std::string>({"after"}));
    require(gameTime.minuteOfDay() == 8 * 60 + 30);

    rules.calls.clear();
    require(gameTime.advanceMinutes(60, *character));
    require(rules.calls == std::vector<std::string>({
        "before", "hour", "after"
    }));

    rules.calls.clear();
    require(gameTime.advanceMinutes(90, *character));
    require(rules.calls == std::vector<std::string>({
        "before", "hour", "hour", "after"
    }));
    require(gameTime.minuteOfDay() == 11 * 60);

    const int previousDay = gameTime.dayNumber();
    require(!gameTime.advanceMinutes(-1, *character));
    require(gameTime.dayNumber() == previousDay);
    require(gameTime.minuteOfDay() == 11 * 60);
}

void testGameTimeCoordinatorAdvancesActiveCharacterEffects()
{
    GameState state;
    state.time.minuteOfDay = 8 * 60;

    TimeSystem time(state.time);
    RecordingRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState charactersState;
    CharacterRepository characters(charactersState);
    CharacterData character;
    character.identity.id = "hero";
    CharacterEffect timed;
    timed.id = "temporary";
    timed.remainingGameMinutes = 75;
    character.activeEffects.push_back(timed);
    CharacterEffect permanent;
    permanent.id = "permanent";
    character.activeEffects.push_back(permanent);
    require(characters.add(character));

    CharacterEffectsSystem effects(characters);
    GameTimeCoordinator gameTime(time, processor, effects);
    CharacterData* active = characters.find("hero");

    require(gameTime.advanceMinutes(30, *active));
    require(active->activeEffects.size() == 2);
    require(active->activeEffects[0].remainingGameMinutes == 45);

    require(gameTime.advanceMinutes(45, *active));
    require(active->activeEffects.size() == 1);
    require(active->activeEffects.front().id == "permanent");
    require(!active->activeEffects.front().remainingGameMinutes);
}

void testGameTimeCoordinatorHandlesMidnight()
{
    GameState state;
    state.time.minuteOfDay = 23 * 60 + 30;

    TimeSystem time(state.time);
    RecordingRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState charactersState;
    CharacterRepository characters(charactersState);
    CharacterData registeredCharacter;
    registeredCharacter.identity.id = "hero";
    require(characters.add(registeredCharacter));
    CharacterEffectsSystem effects(characters);
    GameTimeCoordinator gameTime(time, processor, effects);
    CharacterData* character = characters.find("hero");

    require(gameTime.advanceMinutes(60, *character));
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


void testSleepRestoresEnergyAndKeepsSleepingUntilWakeUp()
{
    GameState state;
    state.time.minuteOfDay = 8 * 60;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.needs.food = 24;
    character.needs.water = 24;
    character.needs.energy = 6;
    character.needsProgress.noSleepTime = 4;
    character.condition.health = 50;

    require(rest.sleep(character, SleepRequest{}));

    require(character.rest.isSleeping);
    require(character.needsProgress.noSleepTime == 0);
    require(character.needs.energy == 24);
    require(character.needs.food == 17);
    require(character.needs.water == 17);
    require(character.condition.health == 55);
    require(gameTime.minuteOfDay() == 15 * 60);

    require(rest.wakeUp(character, WakeUpMode::GetUp));
    require(!character.rest.isSleeping);
}


void testSleepAboveTwelveRestoresToFullInCalculatedTime()
{
    GameState state;
    state.time.minuteOfDay = 9 * 60 + 15;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.needs.energy = 18;

    require(rest.sleep(character, SleepRequest{}));
    require(character.needs.energy == 24);
    require(gameTime.minuteOfDay() == 11 * 60 + 15);
}

void testSleepDoesNotRestoreHealthWhenFoodIsLow()
{
    GameState state;
    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.needs.food = 7;
    character.needs.energy = 18;
    character.condition.health = 40;

    require(rest.sleep(character, SleepRequest{}));
    require(character.condition.health == 40);
}

void testShortSleepUsesSevenHourRule()
{
    GameState state;
    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.needs.energy = 12;

    require(rest.sleep(character, SleepRequest{}));
    require(character.needs.energy == 24);
    require(gameTime.minuteOfDay() == 7 * 60);
    require(character.rest.isSleeping);
}

void testAlarmSleepCrossesMidnight()
{
    GameState state;
    state.time.minuteOfDay = 22 * 60;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.needs.energy = 6;

    SleepRequest request;
    request.alarmEnabled = true;
    request.alarmMinuteOfDay = 2 * 60;

    require(rest.sleep(character, request));
    require(gameTime.dayNumber() == 2);
    require(gameTime.minuteOfDay() == 2 * 60);
    require(character.needs.energy == 18);
    require(character.needs.food == 20);
    require(character.needs.water == 20);
    require(character.rest.isSleeping);
}

void testAlcoholSleepEffectsAndAlarmRecoveryRate()
{
    GameState state;
    state.time.minuteOfDay = 22 * 60;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.needs.energy = 6;

    SleepRequest request;
    request.alcoholLevel = 3;
    request.alarmEnabled = true;
    request.alarmMinuteOfDay = 2 * 60;

    require(rest.sleep(character, request));
    require(gameTime.dayNumber() == 2);
    require(gameTime.minuteOfDay() == 2 * 60);
    require(character.needs.energy == 14);
    require(character.needs.water == 11);
    require(character.condition.mood == 47);
}

void testSickAlarmUsesSourceAlarmRate()
{
    GameState state;
    state.time.minuteOfDay = 22 * 60;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.needs.energy = 6;

    SleepRequest request;
    request.isSick = true;
    request.alarmEnabled = true;
    request.alarmMinuteOfDay = 2 * 60;

    require(rest.sleep(character, request));
    // The QSP duration calculation checks sickness, but the alarm recovery
    // branch checks alcohol only. Preserve that source behavior.
    require(character.needs.energy == 18);
    require(character.condition.mood == 97);
    require(gameTime.dayNumber() == 2);
    require(gameTime.minuteOfDay() == 2 * 60);
}

void testInvalidSleepRequestDoesNotMutateState()
{
    GameState state;
    state.time.minuteOfDay = 8 * 60;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.needs.energy = 10;
    character.needsProgress.noSleepTime = 5;

    SleepRequest request;
    request.alarmEnabled = true;
    request.alarmMinuteOfDay = 1440;

    require(!rest.sleep(character, request));
    require(!character.rest.isSleeping);
    require(character.needs.energy == 10);
    require(character.needsProgress.noSleepTime == 5);
    require(gameTime.minuteOfDay() == 8 * 60);
}

void testFailedSleepAdvanceRollsBackCharacter()
{
    GameState state;
    state.time.dayNumber = std::numeric_limits<int>::max();
    state.time.minuteOfDay = 23 * 60;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.needs.energy = 6;
    character.needsProgress.noSleepTime = 7;
    character.condition.health = 40;

    require(!rest.sleep(character, SleepRequest{}));
    require(!character.rest.isSleeping);
    require(character.needs.energy == 6);
    require(character.needsProgress.noSleepTime == 7);
    require(character.condition.health == 40);
    require(gameTime.dayNumber() == std::numeric_limits<int>::max());
    require(gameTime.minuteOfDay() == 23 * 60);
}


void testWakeUpDressedAdvancesFifteenMinutes()
{
    GameState state;
    state.time.minuteOfDay = 8 * 60;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.rest.isSleeping = true;
    character.needs.food = 20;
    character.needs.water = 20;

    require(rest.wakeUp(character, WakeUpMode::GetDressed));
    require(!character.rest.isSleeping);
    require(gameTime.minuteOfDay() == 8 * 60 + 15);
    require(character.needs.food == 20);
    require(character.needs.water == 20);

    // Repeated wake-up is a harmless no-op.
    require(rest.wakeUp(character, WakeUpMode::GetDressed));
    require(gameTime.minuteOfDay() == 8 * 60 + 15);
}

void testWakeUpWithoutDressingDoesNotAdvanceTime()
{
    GameState state;
    state.time.minuteOfDay = 8 * 60;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.rest.isSleeping = true;

    require(rest.wakeUp(character, WakeUpMode::GetUp));
    require(!character.rest.isSleeping);
    require(gameTime.minuteOfDay() == 8 * 60);
}

void testWakeUpDressedRollsBackWhenTimeCannotAdvance()
{
    GameState state;
    state.time.dayNumber = std::numeric_limits<int>::max();
    state.time.minuteOfDay = 23 * 60 + 50;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.rest.isSleeping = true;
    character.needs.food = 17;

    require(!rest.wakeUp(character, WakeUpMode::GetDressed));
    require(character.rest.isSleeping);
    require(character.needs.food == 17);
    require(gameTime.minuteOfDay() == 23 * 60 + 50);
}

void testAlarmMoodPenaltyAlsoAppliesAtNaturalWakeTime()
{
    GameState state;
    state.time.minuteOfDay = 9 * 60 + 15;

    TimeSystem time(state.time);
    ProvinceNeedsRules rules;
    NeedsTimeProcessor processor(rules);
    CharactersState effectCharactersState;
    CharacterRepository effectCharacters(effectCharactersState);
    CharacterEffectsSystem effects(effectCharacters);
    GameTimeCoordinator gameTime(time, processor, effects);
    ProvinceRestSystem rest(gameTime);

    CharacterData character;
    character.needs.energy = 18;

    SleepRequest request;
    request.alarmEnabled = true;
    request.alarmMinuteOfDay = 11 * 60 + 15;

    require(rest.sleep(character, request));
    require(gameTime.minuteOfDay() == 11 * 60 + 15);
    require(character.condition.mood == 97);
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
    testGameTimeCoordinatorAdvancesActiveCharacterEffects();
    testGameTimeCoordinatorHandlesMidnight();
    testProcessorRunsConsequencesWithoutElapsedHours();
    testProcessorPhaseOrder();
    testSleepRestoresEnergyAndKeepsSleepingUntilWakeUp();
    testSleepAboveTwelveRestoresToFullInCalculatedTime();
    testSleepDoesNotRestoreHealthWhenFoodIsLow();
    testShortSleepUsesSevenHourRule();
    testAlarmSleepCrossesMidnight();
    testAlcoholSleepEffectsAndAlarmRecoveryRate();
    testSickAlarmUsesSourceAlarmRate();
    testInvalidSleepRequestDoesNotMutateState();
    testFailedSleepAdvanceRollsBackCharacter();
    testWakeUpDressedAdvancesFifteenMinutes();
    testWakeUpWithoutDressingDoesNotAdvanceTime();
    testWakeUpDressedRollsBackWhenTimeCannotAdvance();
    testAlarmMoodPenaltyAlsoAppliesAtNaturalWakeTime();
}
