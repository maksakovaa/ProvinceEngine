#include "Engine/Gameplay/Scenarios/ScenarioWaitResolver.h"

#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

ScenarioInstanceState makeInstance(
    std::string instanceId,
    ScenarioWaitState wait)
{
    ScenarioInstanceState instance;
    instance.instanceId = std::move(instanceId);
    instance.scenarioId = "test";
    instance.execution.push(ScriptFrame("test", "waiting"));
    instance.waitState = std::move(wait);
    return instance;
}

void testPlayerChoiceRequiresMatchingInstanceAndChoiceSet()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("one", PlayerChoiceWait{"main_menu", "after_menu"}));

    ScenarioWaitResolutionInput input;
    input.choices = {
        {"other", "main_menu", "start"},
        {"one", "other_menu", "start"},
        {"one", "main_menu", ""}
    };

    const auto none = ScenarioWaitResolver{}.resolve(state, input);
    require(none.empty());

    input.choices.push_back({"one", "main_menu", "continue"});
    const auto ready = ScenarioWaitResolver{}.resolve(state, input);
    require(ready.size() == 1);
    require(ready[0].instanceId == "one");
    require(ready[0].resumePointId == "after_menu");
    require(ready[0].reason == ScenarioResumeReason::PlayerChoice);
    require(ready[0].payload == "continue");
}

void testGameTimeUsesAbsoluteMinutesAndInclusiveBoundary()
{
    GameState state;
    state.time.dayNumber = 2;
    state.time.minuteOfDay = 15;
    state.scenarios.instances.push_back(
        makeInstance("later", GameTimeWait{1456, "resume"}));
    state.scenarios.instances.push_back(
        makeInstance("due", GameTimeWait{1455, "resume_due"}));

    const auto ready = ScenarioWaitResolver{}.resolve(state);
    require(ready.size() == 1);
    require(ready[0].instanceId == "due");
    require(ready[0].reason == ScenarioResumeReason::GameTime);
}

void testInvalidTimeDoesNotReleaseTimeWaits()
{
    GameState state;
    state.time.dayNumber = 0;
    state.scenarios.instances.push_back(
        makeInstance("timed", GameTimeWait{0, "resume"}));

    require(ScenarioWaitResolver{}.resolve(state).empty());
}

void testEventsReleaseAllMatchingInstancesInStableOrder()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("first", EventWait{"door_opened", "resume_first"}));
    state.scenarios.instances.push_back(
        makeInstance("other", EventWait{"bell", "resume_other"}));
    state.scenarios.instances.push_back(
        makeInstance("second", EventWait{"door_opened", "resume_second"}));

    ScenarioWaitResolutionInput input;
    input.events = {"door_opened"};

    const auto ready = ScenarioWaitResolver{}.resolve(state, input);
    require(ready.size() == 2);
    require(ready[0].instanceId == "first");
    require(ready[1].instanceId == "second");
    require(ready[0].payload == "door_opened");
}

void testDialogueWaitRequiresExplicitContinueSignal()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("dialogue", ContinueWait{"A line of dialogue.", "after_line"}));
    ScenarioWaitResolutionInput input;

    require(ScenarioWaitResolver{}.resolve(state, input).empty());
    input.continueInstanceIds.push_back("another");
    require(ScenarioWaitResolver{}.resolve(state, input).empty());
    input.continueInstanceIds.push_back("dialogue");
    input.continueInstanceIds.push_back("dialogue");

    const auto ready = ScenarioWaitResolver{}.resolve(state, input);
    require(ready.size() == 2);
    require(ready[0].instanceId == "dialogue");
    require(ready[0].resumePointId == "after_line");
    require(ready[0].reason == ScenarioResumeReason::PlayerContinue);
    require(ready[0].payload.empty());
}

void testResolverDoesNotMutateState()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("choice", PlayerChoiceWait{"choices", "continue"}));
    state.scenarios.instances.push_back(
        makeInstance("event", EventWait{"changed", "after_event"}));

    ScenarioWaitResolutionInput input;
    input.choices.push_back({"choice", "choices", "option_a"});
    input.events.push_back("changed");

    const auto beforeCount = state.scenarios.instances.size();
    const auto beforeChoiceId = std::get<PlayerChoiceWait>(
        state.scenarios.instances[0].waitState).choiceSetId;

    const auto ready = ScenarioWaitResolver{}.resolve(state, input);
    require(ready.size() == 2);
    require(state.scenarios.instances.size() == beforeCount);
    require(std::get<PlayerChoiceWait>(
        state.scenarios.instances[0].waitState).choiceSetId == beforeChoiceId);
    require(std::holds_alternative<EventWait>(
        state.scenarios.instances[1].waitState));
}
}

int main()
{
    testPlayerChoiceRequiresMatchingInstanceAndChoiceSet();
    testGameTimeUsesAbsoluteMinutesAndInclusiveBoundary();
    testInvalidTimeDoesNotReleaseTimeWaits();
    testEventsReleaseAllMatchingInstancesInStableOrder();
    testDialogueWaitRequiresExplicitContinueSignal();
    testResolverDoesNotMutateState();
}
