#include "Engine/Gameplay/Scenarios/ScenarioWakeupCoordinator.h"

#include <cstdlib>
#include <string>
#include <utility>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

ScenarioInstanceState makeInstance(
    std::string id,
    ScenarioWaitState wait)
{
    ScenarioInstanceState instance;
    instance.instanceId = std::move(id);
    instance.scenarioId = "test";
    require(instance.execution.push(ScriptFrame("test", "waiting")));
    instance.waitState = std::move(wait);
    return instance;
}

void testPlayerChoiceFlowsThroughResolverAndScheduler()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("menu", PlayerChoiceWait{"main_menu", "after_menu"}));

    ScenarioWaitResolutionInput input;
    input.choices.push_back({"menu", "main_menu", "continue"});

    const auto result = ScenarioWakeupCoordinator{}.dispatch(state, input, 8);
    require(result.readyCount == 1);
    require(result.schedule.processed.size() == 1);
    require(result.schedule.processed.front().succeeded());
    require(result.schedule.deferred.empty());

    const auto& instance = state.scenarios.instances.front();
    require(std::holds_alternative<NoScenarioWait>(instance.waitState));
    require(instance.execution.current()->fragmentId() == "after_menu");
    require(instance.pendingResumeInput.has_value());
    require(instance.pendingResumeInput->reason == ScenarioResumeReason::PlayerChoice);
    require(instance.pendingResumeInput->payload == "continue");
}

void testEventsWakeAllMatchingInstances()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("first", EventWait{"door_opened", "first_resume"}));
    state.scenarios.instances.push_back(
        makeInstance("second", EventWait{"door_opened", "second_resume"}));
    state.scenarios.instances.push_back(
        makeInstance("unrelated", EventWait{"bell", "bell_resume"}));

    ScenarioWaitResolutionInput input;
    input.events.push_back("door_opened");

    const auto result = ScenarioWakeupCoordinator{}.dispatch(state, input, 8);
    require(result.readyCount == 2);
    require(result.schedule.processed.size() == 2);
    require(result.schedule.processed[0].succeeded());
    require(result.schedule.processed[1].succeeded());
    require(state.scenarios.instances[0].pendingResumeInput->payload == "door_opened");
    require(state.scenarios.instances[1].pendingResumeInput->payload == "door_opened");
    require(std::holds_alternative<EventWait>(state.scenarios.instances[2].waitState));
}

void testTimeWaitsAreEvaluatedAgainstCurrentGameState()
{
    GameState state;
    state.time.dayNumber = 2;
    state.time.minuteOfDay = 30;
    state.scenarios.instances.push_back(
        makeInstance("due", GameTimeWait{1470, "time_resume"}));
    state.scenarios.instances.push_back(
        makeInstance("later", GameTimeWait{1471, "later_resume"}));

    const auto result = ScenarioWakeupCoordinator{}.dispatch(state, {}, 8);
    require(result.readyCount == 1);
    require(result.schedule.processed.size() == 1);
    require(result.schedule.processed.front().succeeded());
    require(state.scenarios.instances[0].pendingResumeInput.has_value());
    require(state.scenarios.instances[0].pendingResumeInput->reason
        == ScenarioResumeReason::GameTime);
    require(!state.scenarios.instances[1].pendingResumeInput.has_value());
}

void testDispatchBudgetReturnsCallerOwnedDeferredRequests()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("one", EventWait{"signal", "resume_one"}));
    state.scenarios.instances.push_back(
        makeInstance("two", EventWait{"signal", "resume_two"}));

    ScenarioWaitResolutionInput input;
    input.events.push_back("signal");

    const auto first = ScenarioWakeupCoordinator{}.dispatch(state, input, 1);
    require(first.readyCount == 2);
    require(first.schedule.processed.size() == 1);
    require(first.schedule.deferred.size() == 1);
    require(first.schedule.deferred.front().instanceId == "two");
    require(std::holds_alternative<NoScenarioWait>(state.scenarios.instances[0].waitState));
    require(std::holds_alternative<EventWait>(state.scenarios.instances[1].waitState));

    const auto second = ScenarioScheduler{}.processReady(
        state, first.schedule.deferred, 1);
    require(second.processed.size() == 1);
    require(second.processed.front().succeeded());
    require(second.deferred.empty());
    require(state.scenarios.instances[1].pendingResumeInput->payload == "signal");
}
}

int main()
{
    testPlayerChoiceFlowsThroughResolverAndScheduler();
    testEventsWakeAllMatchingInstances();
    testTimeWaitsAreEvaluatedAgainstCurrentGameState();
    testDispatchBudgetReturnsCallerOwnedDeferredRequests();
}
