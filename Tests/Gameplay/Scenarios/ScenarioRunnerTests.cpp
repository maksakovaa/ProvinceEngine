#include "Engine/Gameplay/Scenarios/ScenarioRunner.h"

#include <cstdlib>
#include <stdexcept>

namespace
{
void require(bool condition, const char* = "")
{
    if (!condition)
        std::abort();
}

ScenarioTask continueFragment(ScriptExecutionContext)
{
    co_yield ContinueInstruction{"finish"};
}

ScenarioTask finishFragment(ScriptExecutionContext)
{
    co_yield CompleteInstruction{};
}

ScenarioTask waitFragment(ScriptExecutionContext)
{
    co_yield WaitForEventInstruction{"door_opened", "after_door"};
}

ScenarioTask dialogueFragment(ScriptExecutionContext)
{
    co_yield ShowTextSequenceInstruction{
        {
            {ScenarioTextKind::Narration, {}, "The street is quiet."},
            {ScenarioTextKind::Dialogue, "Stranger", "Could you help me?"},
            {ScenarioTextKind::Narration, {}, "The stranger waits for your answer."}
        },
        "after_line"
    };
}

ScenarioTask calledFragment(ScriptExecutionContext)
{
    co_yield ReturnInstruction{};
}

ScenarioTask callFragment(ScriptExecutionContext)
{
    co_yield CallInstruction{"helpers", "work", "after_call", {}, 2};
}

ScenarioTask afterCallFragment(ScriptExecutionContext)
{
    co_yield CompleteInstruction{};
}

ScenarioTask brokenContinueFragment(ScriptExecutionContext)
{
    co_yield ContinueInstruction{"not_declared"};
}

ScenarioTask brokenCallFragment(ScriptExecutionContext)
{
    co_yield CallInstruction{"helpers", "work", "missing_return", {}, 2};
}

ScenarioTask failingFragment(ScriptExecutionContext)
{
    throw std::runtime_error("test failure");
    co_return;
}

void addInstance(GameState& state, std::string id,
                 std::string scenario, std::uint32_t version,
                 std::string fragment)
{
    ScenarioInstanceState instance;
    instance.instanceId = std::move(id);
    instance.scenarioId = std::move(scenario);
    instance.scenarioVersion = version;
    require(instance.execution.push(
        ScriptFrame{instance.scenarioId, std::move(fragment), {}, {}, {}, version}));
    state.scenarios.instances.push_back(std::move(instance));
}

void testContinueThenComplete()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"start", "finish"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "start", continueFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "finish", finishFragment)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "one", "story", 1, "start");
    ScenarioRunner runner{registry};

    const auto run = runner.run(state, "one", 4);
    require(run.status == ScenarioRunStatus::Completed);
    require(run.instructionsProcessed == 2);
    require(run.trace.size() == 2);
    require(run.trace[0].kind == ScenarioTraceEventKind::Continue
                && run.trace[0].sourceFragmentId == "start"
                && run.trace[0].targetFragmentId == "finish",
            "continue transition recorded");
    require(run.trace[1].kind == ScenarioTraceEventKind::Complete,
            "completion recorded separately");
    require(state.scenarios.instances.empty());
}

void testWaitPersistsResumePointAndBlocksExecution()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"wait", "after_door"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "wait", waitFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "after_door", finishFragment)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "one", "story", 1, "wait");
    ScenarioRunner runner{registry};

    const auto run = runner.run(state, "one", 3);
    require(run.status == ScenarioRunStatus::Waiting);
    require(run.instructionsProcessed == 1);
    require(run.trace.size() == 1
                && run.trace.front().kind == ScenarioTraceEventKind::WaitForEvent
                && run.trace.front().signalId == "door_opened",
            "event wait and signal recorded");
    require(std::holds_alternative<EventWait>(
        state.scenarios.instances.front().waitState));
    require(state.scenarios.instances.front().execution.current()->fragmentId()
        == "after_door");

    const auto blocked = runner.run(state, "one", 3);
    require(blocked.status == ScenarioRunStatus::Waiting);
    require(blocked.instructionsProcessed == 0);
}

void testDialogueInstructionPersistsTextAndResumePoint()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"line", "after_line"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "line", dialogueFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "after_line", finishFragment)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "dialogue", "story", 1, "line");
    const auto run = ScenarioRunner{registry}.run(state, "dialogue", 1);
    require(run.status == ScenarioRunStatus::Waiting);
    require(run.trace.size() == 1
        && run.trace.front().kind == ScenarioTraceEventKind::WaitForContinue);
    const auto* wait = std::get_if<ContinueWait>(
        &state.scenarios.instances.front().waitState);
    require(wait && wait->lines.size() == 3 && wait->currentLineIndex == 0
        && wait->currentLine()
        && wait->currentLine()->kind == ScenarioTextKind::Narration
        && wait->currentLine()->text == "The street is quiet."
        && wait->resumePointId == "after_line");
}

void testCallAndReturnUsePersistentExecutionStack()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"start", "after_call"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerScenario({"helpers", 2, {"work"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "start", callFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "story", 1, "after_call", afterCallFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "helpers", 2, "work", calledFragment)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "one", "story", 1, "start");
    ScenarioRunner runner{registry};

    const auto run = runner.run(state, "one", 5);
    require(run.status == ScenarioRunStatus::Completed);
    require(run.instructionsProcessed == 3);
    require(run.trace.size() == 3
                && run.trace[0].kind == ScenarioTraceEventKind::Call
                && run.trace[1].kind == ScenarioTraceEventKind::Return
                && run.trace[2].kind == ScenarioTraceEventKind::Complete,
            "call and return remain distinct from normal transitions");
    require(state.scenarios.instances.empty());
}

void testInstructionBudgetIsBounded()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"start", "finish"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "start", continueFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "finish", finishFragment)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "one", "story", 1, "start");
    ScenarioRunner runner{registry};

    const auto run = runner.run(state, "one", 1);
    require(run.status == ScenarioRunStatus::InstructionBudgetExhausted);
    require(run.instructionsProcessed == 1);
    require(state.scenarios.instances.front().execution.current()->fragmentId()
        == "finish");
}


void testInvalidContinuationReferencesAreRejected()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"start", "finish"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "story", 1, "start", brokenContinueFragment)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "one", "story", 1, "start");
    ScenarioRunner runner{registry};
    const auto run = runner.run(state, "one", 1);

    require(run.status == ScenarioRunStatus::InvalidInstructionReference);
    require(state.scenarios.instances.size() == 1);
    require(state.scenarios.instances.front().execution.current()->fragmentId()
        == "start");
}

void testCallRequiresValidReturnAndTargetReferences()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"start", "after_call"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerScenario({"helpers", 2, {"work"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "story", 1, "start", brokenCallFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "story", 1, "after_call", afterCallFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "helpers", 2, "work", calledFragment)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "one", "story", 1, "start");
    ScenarioRunner runner{registry};
    const auto run = runner.run(state, "one", 1);

    require(run.status == ScenarioRunStatus::InvalidInstructionReference);
    require(state.scenarios.instances.front().execution.depth() == 1);
}

void testMissingFactoryAndCoroutineFailureAreReported()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"missing", "fail"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "fail", failingFragment)
        == ScenarioFragmentRegistrationStatus::Registered);

    GameState state;
    addInstance(state, "one", "story", 1, "missing");
    ScenarioRunner runner{registry};
    require(runner.run(state, "one", 1).status
        == ScenarioRunStatus::MissingFragmentFactory);

    state.scenarios.instances.front().execution.clear();
    require(state.scenarios.instances.front().execution.push(
        ScriptFrame{"story", "fail"}));
    const auto failed = runner.run(state, "one", 1);
    require(failed.status == ScenarioRunStatus::Failed);
    require(failed.exception != nullptr);
    require(state.scenarios.instances.size() == 1);
}
}

int main()
{
    testContinueThenComplete();
    testWaitPersistsResumePointAndBlocksExecution();
    testDialogueInstructionPersistsTextAndResumePoint();
    testCallAndReturnUsePersistentExecutionStack();
    testInstructionBudgetIsBounded();
    testInvalidContinuationReferencesAreRejected();
    testCallRequiresValidReturnAndTargetReferences();
    testMissingFactoryAndCoroutineFailureAreReported();
}
