#include "Engine/Gameplay/Scenarios/ScenarioRuntime.h"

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
    instance.execution.push(ScriptFrame("test", "suspended"));
    instance.waitState = std::move(wait);
    return instance;
}

void testChoiceResumeAdvancesFrameAndReturnsOption()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("talk-1", PlayerChoiceWait{"greeting", "after_choice"}));

    const ScenarioResumeRequest request{
        "talk-1", "after_choice", ScenarioResumeReason::PlayerChoice, "ask_name"
    };
    const auto result = ScenarioRuntime{}.resume(state, request);

    require(result.succeeded());
    require(result.payload == "ask_name");
    const auto& instance = state.scenarios.instances.front();
    require(instance.execution.current()->fragmentId() == "after_choice");
    require(std::holds_alternative<NoScenarioWait>(instance.waitState));
}

void testGameTimeResumeHasNoPayload()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("timer", GameTimeWait{100, "after_delay"}));

    const auto result = ScenarioRuntime{}.resume(
        state, {"timer", "after_delay", ScenarioResumeReason::GameTime, {}});

    require(result.succeeded());
    require(result.payload.empty());
    require(state.scenarios.instances.front().execution.current()->fragmentId()
        == "after_delay");
}

void testEventResumeReturnsEventId()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("event", EventWait{"door_opened", "after_door"}));

    const auto result = ScenarioRuntime{}.resume(
        state, {"event", "after_door", ScenarioResumeReason::Event, "door_opened"});

    require(result.succeeded());
    require(result.payload == "door_opened");
}

void testStaleRequestDoesNotMutateState()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("choice", PlayerChoiceWait{"menu", "continue"}));

    const auto result = ScenarioRuntime{}.resume(
        state, {"choice", "wrong_point", ScenarioResumeReason::PlayerChoice, "yes"});

    require(result.status == ScenarioResumeStatus::StaleRequest);
    const auto& instance = state.scenarios.instances.front();
    require(instance.execution.current()->fragmentId() == "suspended");
    require(std::holds_alternative<PlayerChoiceWait>(instance.waitState));
}

void testUnknownAndAmbiguousInstancesAreRejected()
{
    GameState state;
    const ScenarioRuntime runtime;

    auto missing = runtime.resume(
        state, {"missing", "next", ScenarioResumeReason::Event, "event"});
    require(missing.status == ScenarioResumeStatus::InstanceNotFound);

    state.scenarios.instances.push_back(
        makeInstance("duplicate", EventWait{"event", "next"}));
    state.scenarios.instances.push_back(
        makeInstance("duplicate", EventWait{"event", "next"}));

    auto ambiguous = runtime.resume(
        state, {"duplicate", "next", ScenarioResumeReason::Event, "event"});
    require(ambiguous.status == ScenarioResumeStatus::AmbiguousInstance);
    require(std::holds_alternative<EventWait>(state.scenarios.instances[0].waitState));
}

void testInvalidExecutionStackDoesNotConsumeWait()
{
    GameState state;
    auto instance = makeInstance("broken", EventWait{"event", "next"});
    instance.execution.clear();
    state.scenarios.instances.push_back(std::move(instance));

    const auto result = ScenarioRuntime{}.resume(
        state, {"broken", "next", ScenarioResumeReason::Event, "event"});

    require(result.status == ScenarioResumeStatus::InvalidExecutionState);
    require(std::holds_alternative<EventWait>(
        state.scenarios.instances.front().waitState));
}
}

int main()
{
    testChoiceResumeAdvancesFrameAndReturnsOption();
    testGameTimeResumeHasNoPayload();
    testEventResumeReturnsEventId();
    testStaleRequestDoesNotMutateState();
    testUnknownAndAmbiguousInstancesAreRejected();
    testInvalidExecutionStackDoesNotConsumeWait();
}
