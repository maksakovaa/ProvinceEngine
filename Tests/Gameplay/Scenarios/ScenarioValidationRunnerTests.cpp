#include "Engine/Gameplay/Scenarios/ScenarioValidationRunner.h"
#include "Engine/Gameplay/Scenarios/ScenarioInstruction.h"
#include "Engine/Gameplay/Scenarios/ScenarioGraphPathGenerator.h"

#include <cstdlib>
#include <stdexcept>

namespace
{
void require(bool condition, const char* = "")
{
    if (!condition)
        std::abort();
}

ScenarioTask continueToFinish(ScriptExecutionContext)
{
    co_yield ContinueInstruction{"finish"};
}

ScenarioTask finish(ScriptExecutionContext)
{
    co_yield CompleteInstruction{};
}

ScenarioTask waitForDoor(ScriptExecutionContext)
{
    co_yield WaitForEventInstruction{"door_opened", "after-door"};
}

ScenarioTask waitForChoice(ScriptExecutionContext)
{
    co_yield WaitForChoiceInstruction{"main_choice", "after-choice"};
}

ScenarioTask waitForBranchChoice(ScriptExecutionContext)
{
    co_yield WaitForChoiceInstruction{"main_choice", "decision"};
}

ScenarioTask branchAfterChoice(ScriptExecutionContext context)
{
    const auto input = context.takeResumeInput();
    if (input && input->payload == "accept")
        co_yield ContinueInstruction{"accepted"};
    else
        co_yield ContinueInstruction{"declined"};
}

ScenarioTask finishAccepted(ScriptExecutionContext)
{
    co_yield CompleteInstruction{};
}

ScenarioTask finishDeclined(ScriptExecutionContext)
{
    co_yield CompleteInstruction{};
}

ScenarioRegistry makeRegistry()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "smoke", 1, {"start", "finish"},
        ScenarioGraphMetadata{{"start"}, {{"start", "finish"}}, {"finish"}}
    }) == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "smoke", 1, "start", continueToFinish)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "smoke", 1, "finish", finish)
        == ScenarioFragmentRegistrationStatus::Registered);
    return registry;
}

void testEntryRunsToCompletionAndMatchesGraph()
{
    auto registry = makeRegistry();
    const auto* definition = registry.find("smoke", 1);
    const auto result = ScenarioValidationRunner{}.validate(*definition, registry);

    require(result.status == ScenarioValidationStatus::Passed);
    require(result.succeeded());
    require(result.entries.size() == 1
        && result.entries.front().runStatus == ScenarioRunStatus::Completed);
    require(result.trace.size() == 2);
    require(result.traceComparison.transitionsObserved == 1);
}

void testExternalWaitProducesPartialResultWithUsefulTrace()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "waiting", 1, {"start", "after-door"},
        ScenarioGraphMetadata{{"start"}, {{"start", "after-door"}}, {"after-door"}}
    }) == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "waiting", 1, "start", waitForDoor)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "waiting", 1, "after-door", finish)
        == ScenarioFragmentRegistrationStatus::Registered);

    const auto result = ScenarioValidationRunner{}.validate(
        *registry.find("waiting", 1), registry);
    require(result.status == ScenarioValidationStatus::PartialWaiting);
    require(result.entries.front().runStatus == ScenarioRunStatus::Waiting);
    require(result.traceComparison.transitionsObserved == 1);
    require(result.trace.front().signalId == "door_opened");
}

void testScriptedEventResumesAndCompletesScenario()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "event_path", 1, {"start", "after-door"},
        ScenarioGraphMetadata{{"start"}, {{"start", "after-door"}}, {"after-door"}}
    }) == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "event_path", 1, "start", waitForDoor)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "event_path", 1, "after-door", finish)
        == ScenarioFragmentRegistrationStatus::Registered);

    ScenarioValidationOptions options;
    ScenarioWaitResolutionInput event;
    event.events.push_back("door_opened");
    options.resumeSignals.push_back(event);

    const auto result = ScenarioValidationRunner{}.validate(
        *registry.find("event_path", 1), registry, {}, options);
    require(result.status == ScenarioValidationStatus::Passed);
    require(result.entries.front().runStatus == ScenarioRunStatus::Completed);
    require(result.trace.size() == 2);
    require(result.traceComparison.transitionsObserved == 1);
}

void testScriptedChoiceResumesAndCompletesScenario()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "choice_path", 1, {"start", "after-choice"},
        ScenarioGraphMetadata{{"start"}, {{"start", "after-choice"}}, {"after-choice"}}
    }) == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "choice_path", 1, "start", waitForChoice)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "choice_path", 1, "after-choice", finish)
        == ScenarioFragmentRegistrationStatus::Registered);

    ScenarioValidationOptions options;
    ScenarioWaitResolutionInput choice;
    choice.choices.push_back({"__scenario_validation__/choice_path/1/0",
                              "main_choice", "accept"});
    options.resumeSignals.push_back(choice);

    const auto result = ScenarioValidationRunner{}.validate(
        *registry.find("choice_path", 1), registry, {}, options);
    require(result.status == ScenarioValidationStatus::Passed);
    require(result.entries.front().runStatus == ScenarioRunStatus::Completed);
    require(result.trace.size() == 2);
}

void testMultiplePathsCoverEveryBranchAndTerminal()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "branching", 1, {"start", "decision", "accepted", "declined"},
        ScenarioGraphMetadata{
            {"start"},
            {{"start", "decision"}, {"decision", "accepted"},
             {"decision", "declined"}},
            {"accepted", "declined"}}
    }) == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "branching", 1, "start", waitForBranchChoice)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "branching", 1, "decision", branchAfterChoice)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "branching", 1, "accepted", finishAccepted)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "branching", 1, "declined", finishDeclined)
        == ScenarioFragmentRegistrationStatus::Registered);

    ScenarioValidationOptions options;
    options.requireCompleteCoverage = true;

    ScenarioWaitResolutionInput accept;
    accept.choices.push_back({"", "main_choice", "accept"});
    options.paths.push_back({"accept", {accept}});

    ScenarioWaitResolutionInput decline;
    decline.choices.push_back({"", "main_choice", "decline"});
    options.paths.push_back({"decline", {decline}});

    const auto result = ScenarioValidationRunner{}.validate(
        *registry.find("branching", 1), registry, {}, options);

    require(result.status == ScenarioValidationStatus::Passed);
    require(result.entries.size() == 2);
    require(result.entries[0].pathId == "accept");
    require(result.entries[1].pathId == "decline");
    require(result.entries[0].runStatus == ScenarioRunStatus::Completed);
    require(result.entries[1].runStatus == ScenarioRunStatus::Completed);
    require(result.coverage.observedFragmentCount == 4);
    require(result.coverage.totalFragmentCount == 4);
    require(result.coverage.observedTransitionCount == 3);
    require(result.coverage.totalTransitionCount == 3);
    require(result.coverageComplete());
    require(result.missingTerminalFragmentIds.empty());
    require(result.observedTerminalFragmentIds.size() == 2);
}

void testGeneratedPathsExecuteBothChoiceBranches()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "generated_branching", 1,
        {"start", "decision", "accepted", "declined"},
        ScenarioGraphMetadata{
            {"start"},
            {{"start", "decision"}, {"decision", "accepted"},
             {"decision", "declined"}},
            {"accepted", "declined"}}
    }) == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "generated_branching", 1, "start", waitForBranchChoice)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "generated_branching", 1, "decision", branchAfterChoice)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "generated_branching", 1, "accepted", finishAccepted)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "generated_branching", 1, "declined", finishDeclined)
        == ScenarioFragmentRegistrationStatus::Registered);

    ScenarioWaitResolutionInput accept;
    accept.choices.push_back({"", "main_choice", "accept"});
    ScenarioWaitResolutionInput decline;
    decline.choices.push_back({"", "main_choice", "decline"});

    const auto* definition = registry.find("generated_branching", 1);
    const auto generated = ScenarioGraphPathGenerator{}.generate(
        *definition,
        {{"start", "decision", accept},
         {"start", "decision", decline}});

    require(generated.succeeded());
    require(!generated.truncated);
    require(generated.paths.size() == 10);

    ScenarioValidationOptions options;
    options.paths = generated.paths;
    options.requireCompleteCoverage = true;
    const auto result = ScenarioValidationRunner{}.validate(
        *definition, registry, {}, options);

    require(result.status == ScenarioValidationStatus::Passed);
    require(result.entries.size() == generated.paths.size());
    for (const auto& entry : result.entries)
        require(entry.runStatus == ScenarioRunStatus::Completed);
    require(result.coverageComplete());
    require(result.observedTerminalFragmentIds.size() == 2);
}

void testIncompleteCoverageCanBeRequired()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "partial_branch", 1, {"start", "decision", "accepted", "declined"},
        ScenarioGraphMetadata{
            {"start"},
            {{"start", "decision"}, {"decision", "accepted"},
             {"decision", "declined"}},
            {"accepted", "declined"}}
    }) == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "partial_branch", 1, "start", waitForBranchChoice)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "partial_branch", 1, "decision", branchAfterChoice)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "partial_branch", 1, "accepted", finishAccepted)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "partial_branch", 1, "declined", finishDeclined)
        == ScenarioFragmentRegistrationStatus::Registered);

    ScenarioValidationOptions options;
    options.requireCompleteCoverage = true;
    ScenarioWaitResolutionInput accept;
    accept.choices.push_back({"", "main_choice", "accept"});
    options.paths.push_back({"accept_only", {accept}});

    const auto result = ScenarioValidationRunner{}.validate(
        *registry.find("partial_branch", 1), registry, {}, options);
    require(result.status == ScenarioValidationStatus::IncompleteCoverage);
    require(!result.coverageComplete());
    require(result.missingTerminalFragmentIds.size() == 1);
    require(result.missingTerminalFragmentIds.front() == "declined");
    require(result.coverage.observedTransitionCount == 2);
    require(result.coverage.totalTransitionCount == 3);
}

void testDuplicatePathIdsAreRejected()
{
    auto registry = makeRegistry();
    ScenarioValidationOptions options;
    options.paths.push_back({"same", {}});
    options.paths.push_back({"same", {}});

    const auto result = ScenarioValidationRunner{}.validate(
        *registry.find("smoke", 1), registry, {}, options);
    require(result.status == ScenarioValidationStatus::InvalidDefinition);
}

void testUndeclaredRuntimeTransitionFailsValidation()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "mismatch", 1, {"start", "finish", "other"},
        ScenarioGraphMetadata{{"start"}, {{"start", "finish"}}, {"finish"}}
    }) == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "mismatch", 1, "start",
        +[](ScriptExecutionContext) -> ScenarioTask {
            co_yield ContinueInstruction{"other"};
        }) == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "mismatch", 1, "finish", finish)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "mismatch", 1, "other", finish)
        == ScenarioFragmentRegistrationStatus::Registered);

    const auto result = ScenarioValidationRunner{}.validate(
        *registry.find("mismatch", 1), registry);
    require(result.status == ScenarioValidationStatus::GraphMismatch);
    require(!result.traceComparison.diagnostics.empty());
}

void testMissingGraphMetadataIsRejected()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"plain", 1, {"start"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("plain", 1, "start", finish)
        == ScenarioFragmentRegistrationStatus::Registered);

    const auto result = ScenarioValidationRunner{}.validate(
        *registry.find("plain", 1), registry);
    require(result.status == ScenarioValidationStatus::InvalidDefinition);
}

void testInstructionBudgetIsReported()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "loop", 1, {"start", "again"},
        ScenarioGraphMetadata{{"start"}, {{"start", "again"}, {"again", "again"}}, {}}
    }) == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "loop", 1, "start",
        +[](ScriptExecutionContext) -> ScenarioTask {
            co_yield ContinueInstruction{"again"};
        }) == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "loop", 1, "again",
        +[](ScriptExecutionContext) -> ScenarioTask {
            co_yield ContinueInstruction{"again"};
        }) == ScenarioFragmentRegistrationStatus::Registered);

    const auto result = ScenarioValidationRunner{}.validate(
        *registry.find("loop", 1), registry, {}, {3});
    require(result.status == ScenarioValidationStatus::InstructionBudgetExceeded);
    require(result.entries.front().instructionsProcessed == 3);
}
}

int main()
{
    testEntryRunsToCompletionAndMatchesGraph();
    testExternalWaitProducesPartialResultWithUsefulTrace();
    testScriptedEventResumesAndCompletesScenario();
    testScriptedChoiceResumesAndCompletesScenario();
    testMultiplePathsCoverEveryBranchAndTerminal();
    testGeneratedPathsExecuteBothChoiceBranches();
    testIncompleteCoverageCanBeRequired();
    testDuplicatePathIdsAreRejected();
    testUndeclaredRuntimeTransitionFailsValidation();
    testMissingGraphMetadataIsRejected();
    testInstructionBudgetIsReported();
}
