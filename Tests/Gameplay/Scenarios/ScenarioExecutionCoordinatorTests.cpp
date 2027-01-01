#include "Engine/Gameplay/Scenarios/ScenarioExecutionCoordinator.h"

#include <cstdlib>

namespace
{
void require(bool condition, const char* = "")
{
    if (!condition)
        std::abort();
}

ScenarioTask waitForDoor(ScriptExecutionContext)
{
    co_yield WaitForEventInstruction{"door_opened", "after_door"};
}

ScenarioTask continueOnce(ScriptExecutionContext)
{
    co_yield ContinueInstruction{"finish"};
}

ScenarioTask finish(ScriptExecutionContext)
{
    co_yield CompleteInstruction{};
}

void addInstance(GameState& state, const std::string& id, const std::string& fragment)
{
    ScenarioInstanceState instance;
    instance.instanceId = id;
    instance.scenarioId = "story";
    instance.scenarioVersion = 1;
    require(instance.execution.push(
        ScriptFrame{"story", fragment, {}, {}, {}, 1}));
    state.scenarios.instances.push_back(std::move(instance));
}

void testSignalWakesAndRunsScenarioInOneCycle()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"wait", "after_door"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "wait", waitForDoor)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "after_door", finish)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "one", "wait");
    ScenarioExecutionCoordinator coordinator{registry};

    ScenarioExecutionInput initial;
    initial.runnableInstanceIds.push_back("one");
    const auto first = coordinator.process(state, initial, 4, 4);
    require(first.runs.size() == 1);
    require(first.runs.front().status == ScenarioRunStatus::Waiting);
    require(first.trace.size() == 1
                && first.trace.front().kind == ScenarioTraceEventKind::WaitForEvent,
            "coordinator aggregates first wait trace");

    ScenarioExecutionInput input;
    input.signals.events.push_back("door_opened");
    const auto resumed = coordinator.process(state, input, 4, 4);
    require(resumed.scheduling.processed.size() == 1);
    require(resumed.scheduling.processed.front().status == ScenarioResumeStatus::Resumed);
    require(resumed.runs.size() == 1);
    require(resumed.runs.front().status == ScenarioRunStatus::Completed);
    require(resumed.trace.size() == 1
                && resumed.trace.front().kind == ScenarioTraceEventKind::Complete,
            "coordinator aggregates resumed completion trace");
    require(state.scenarios.instances.empty());
}

void testInstructionBudgetDefersRunnableInstance()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"start", "finish"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "start", continueOnce)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "finish", finish)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "one", "start");
    ScenarioExecutionCoordinator coordinator{registry};

    ScenarioExecutionInput initial;
    initial.runnableInstanceIds.push_back("one");
    const auto first = coordinator.process(state, initial, 0, 1);
    require(first.instructionsProcessed == 1);
    require(first.runs.size() == 1);
    require(first.runs.front().status == ScenarioRunStatus::InstructionBudgetExhausted);
    require(first.deferredRunnableInstanceIds.size() == 1);
    require(first.deferredRunnableInstanceIds.front() == "one");

    ScenarioExecutionInput next;
    next.runnableInstanceIds = first.deferredRunnableInstanceIds;
    const auto second = coordinator.process(state, next, 0, 1);
    require(second.instructionsProcessed == 1);
    require(second.runs.size() == 1);
    require(second.runs.front().status == ScenarioRunStatus::Completed);
    require(state.scenarios.instances.empty());
}

void testMultipleDeferredRequestsForOneInstanceKeepTheirOrder()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"after_text"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "after_text", finish)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "text", "after_text");
    auto& instance = state.scenarios.instances.front();
    ContinueWait wait{
        {
            {ScenarioTextKind::Narration, {}, "First."},
            {ScenarioTextKind::Dialogue, "Speaker", "Second."},
            {ScenarioTextKind::Narration, {}, "Third."}
        },
        "after_text"
    };
    wait.currentLineIndex = 1;
    instance.waitState = std::move(wait);

    ScenarioExecutionCoordinator coordinator{registry};
    ScenarioExecutionInput firstInput;
    firstInput.deferredResumeRequests = {
        {"text", "after_text", ScenarioResumeReason::PlayerContinue, {}},
        {"text", "after_text", ScenarioResumeReason::PlayerContinue, {}}
    };

    const auto first = coordinator.process(state, firstInput, 1, 4);
    require(first.scheduling.processed.size() == 1);
    require(first.scheduling.processed.front().status
        == ScenarioResumeStatus::AdvancedTextLine);
    require(first.scheduling.deferred.size() == 1);
    require(std::get<ContinueWait>(instance.waitState).currentLineIndex == 2);

    ScenarioExecutionInput secondInput;
    secondInput.deferredResumeRequests = first.scheduling.deferred;
    const auto second = coordinator.process(state, secondInput, 1, 4);
    require(second.scheduling.processed.size() == 1);
    require(second.scheduling.processed.front().status == ScenarioResumeStatus::Resumed);
    require(second.runs.size() == 1);
    require(second.runs.front().status == ScenarioRunStatus::Completed);
    require(state.scenarios.instances.empty());
}

void testDispatchBudgetPreservesDeferredResumeRequests()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"wait", "after_door"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "wait", waitForDoor)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "after_door", finish)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "one", "wait");
    addInstance(state, "two", "wait");
    ScenarioExecutionCoordinator coordinator{registry};

    // Both instances must enter EventWait before the event is published.
    ScenarioExecutionInput start;
    start.runnableInstanceIds = {"one", "two"};
    const auto started = coordinator.process(state, start, 0, 4);
    require(started.runs.size() == 2);
    require(started.runs[0].status == ScenarioRunStatus::Waiting);
    require(started.runs[1].status == ScenarioRunStatus::Waiting);

    ScenarioExecutionInput initial;
    initial.signals.events.push_back("door_opened");
    const auto first = coordinator.process(state, initial, 1, 4);
    require(first.scheduling.processed.size() == 1);
    require(first.scheduling.deferred.size() == 1);

    ScenarioExecutionInput next;
    next.deferredResumeRequests = first.scheduling.deferred;
    const auto second = coordinator.process(state, next, 1, 4);
    require(second.scheduling.processed.size() == 1);
    require(second.scheduling.processed.front().status == ScenarioResumeStatus::Resumed);
    require(second.runs.size() == 1);
}
}

int main()
{
    testSignalWakesAndRunsScenarioInOneCycle();
    testInstructionBudgetDefersRunnableInstance();
    testDispatchBudgetPreservesDeferredResumeRequests();
    testMultipleDeferredRequestsForOneInstanceKeepTheirOrder();
}
