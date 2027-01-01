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
    const auto pending = ScenarioRuntime{}.pendingResumeInput(state, "talk-1");
    require(pending.has_value());
    require(pending->reason == ScenarioResumeReason::PlayerChoice);
    require(pending->payload == "ask_name");
}

void testPlayerContinueResumeStoresEmptyPayload()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("dialogue", ContinueWait{"A line.", "after_line"}));

    const auto result = ScenarioRuntime{}.resume(
        state, {"dialogue", "after_line", ScenarioResumeReason::PlayerContinue, {}});

    require(result.succeeded());
    require(result.payload.empty());
    const auto pending = ScenarioRuntime{}.pendingResumeInput(state, "dialogue");
    require(pending.has_value());
    require(pending->reason == ScenarioResumeReason::PlayerContinue);
    require(pending->payload.empty());
    require(state.scenarios.instances.front().execution.current()->fragmentId()
        == "after_line");
}

void testTextSequenceAdvancesOneLineWithoutResumingScenario()
{
    GameState state;
    auto instance = makeInstance(
        "sequence",
        ContinueWait{
            {
                {ScenarioTextKind::Narration, {}, "The door opens."},
                {ScenarioTextKind::Dialogue, "Anna", "Come in."}
            },
            "after_sequence"
        });
    state.scenarios.instances.push_back(std::move(instance));

    const auto result = ScenarioRuntime{}.resume(
        state, {"sequence", "after_sequence", ScenarioResumeReason::PlayerContinue, {}});

    require(result.status == ScenarioResumeStatus::AdvancedTextLine);
    require(!result.succeeded());
    const auto& wait = std::get<ContinueWait>(
        state.scenarios.instances.front().waitState);
    require(wait.currentLineIndex == 1);
    require(wait.currentLine()->kind == ScenarioTextKind::Dialogue);
    require(wait.currentLine()->speaker == "Anna");
    require(!state.scenarios.instances.front().pendingResumeInput.has_value());
    require(state.scenarios.instances.front().execution.current()->fragmentId()
        == "suspended");

    const auto completed = ScenarioRuntime{}.resume(
        state, {"sequence", "after_sequence", ScenarioResumeReason::PlayerContinue, {}});
    require(completed.succeeded());
    require(std::holds_alternative<NoScenarioWait>(
        state.scenarios.instances.front().waitState));
    require(state.scenarios.instances.front().execution.current()->fragmentId()
        == "after_sequence");
    const auto pending = ScenarioRuntime{}.pendingResumeInput(state, "sequence");
    require(pending && pending->reason == ScenarioResumeReason::PlayerContinue);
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
    const auto pending = ScenarioRuntime{}.pendingResumeInput(state, "timer");
    require(pending.has_value());
    require(pending->reason == ScenarioResumeReason::GameTime);
    require(pending->payload.empty());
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
    const auto pending = ScenarioRuntime{}.pendingResumeInput(state, "event");
    require(pending.has_value());
    require(pending->reason == ScenarioResumeReason::Event);
    require(pending->payload == "door_opened");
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

void testExecutionContextUsesRuntimeStateScopes()
{
    GameState state;
    auto instance = makeInstance("active", NoScenarioWait{});
    instance.variables.set("shared", 2.0);
    VariableStore arguments;
    arguments.set("argument", std::string("from-frame"));
    instance.execution.clear();
    instance.execution.push(ScriptFrame(
        "test", "running", "", std::move(arguments)));
    state.scenarios.globalVariables.set("global", 1.0);
    state.scenarios.instances.push_back(std::move(instance));

    auto context = ScenarioRuntime{}.executionContext(state, "active");
    require(context.has_value());
    require(std::get<double>(*context->find("GLOBAL")) == 1.0);
    require(std::get<double>(*context->find("shared")) == 2.0);
    require(std::get<std::string>(*context->find("ARGUMENT")) == "from-frame");

    require(context->assign(VariableScope::Global, "global", 10.0));
    require(context->assign(VariableScope::Instance, "shared", 20.0));
    require(context->assign(VariableScope::Local, "local", 30.0));
    require(std::get<double>(*state.scenarios.globalVariables.find("global")) == 10.0);
    require(std::get<double>(*state.scenarios.instances[0].variables.find("shared")) == 20.0);
    require(std::get<double>(*context->find("local")) == 30.0);
}

void testExecutionContextRejectsMissingAmbiguousAndInvalidInstances()
{
    GameState state;
    const ScenarioRuntime runtime;
    require(!runtime.executionContext(state, "missing").has_value());
    require(!runtime.executionContext(state, "").has_value());

    state.scenarios.instances.push_back(makeInstance("duplicate", NoScenarioWait{}));
    state.scenarios.instances.push_back(makeInstance("duplicate", NoScenarioWait{}));
    require(!runtime.executionContext(state, "duplicate").has_value());

    state.scenarios.instances.clear();
    auto invalid = makeInstance("invalid", NoScenarioWait{});
    invalid.execution.clear();
    state.scenarios.instances.push_back(std::move(invalid));
    require(!runtime.executionContext(state, "invalid").has_value());
}

void testExecutionContextCanReadAndConsumePendingResumeInput()
{
    GameState state;
    auto instance = makeInstance(
        "context-input", NoScenarioWait{});
    instance.pendingResumeInput = ScenarioResumeInput{
        ScenarioResumeReason::PlayerChoice, "continue"};
    state.scenarios.instances.push_back(std::move(instance));

    auto context = ScenarioRuntime{}.executionContext(state, "context-input");
    require(context.has_value());
    const auto* pending = context->resumeInput();
    require(pending != nullptr);
    require(pending->reason == ScenarioResumeReason::PlayerChoice);
    require(pending->payload == "continue");

    const auto consumed = context->takeResumeInput();
    require(consumed.has_value());
    require(consumed->payload == "continue");
    require(context->resumeInput() == nullptr);
    require(!state.scenarios.instances.front().pendingResumeInput.has_value());
}

void testResumeInputCanBeConsumedExactlyOnce()
{
    GameState state;
    state.scenarios.instances.push_back(
        makeInstance("consume", EventWait{"signal", "after_signal"}));
    const ScenarioRuntime runtime;
    require(runtime.resume(state, {"consume", "after_signal", ScenarioResumeReason::Event, "signal"}).succeeded());

    const auto first = runtime.consumeResumeInput(state, "consume");
    require(first.has_value());
    require(first->reason == ScenarioResumeReason::Event);
    require(first->payload == "signal");
    require(!runtime.pendingResumeInput(state, "consume").has_value());
    require(!runtime.consumeResumeInput(state, "consume").has_value());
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
    testPlayerContinueResumeStoresEmptyPayload();
    testTextSequenceAdvancesOneLineWithoutResumingScenario();
    testGameTimeResumeHasNoPayload();
    testEventResumeReturnsEventId();
    testStaleRequestDoesNotMutateState();
    testUnknownAndAmbiguousInstancesAreRejected();
    testExecutionContextUsesRuntimeStateScopes();
    testExecutionContextRejectsMissingAmbiguousAndInvalidInstances();
    testInvalidExecutionStackDoesNotConsumeWait();
    testResumeInputCanBeConsumedExactlyOnce();
    testExecutionContextCanReadAndConsumePendingResumeInput();
}
