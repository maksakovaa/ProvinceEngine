#include "Engine/Gameplay/Scenarios/ScenarioTestReadinessAnalyzer.h"

#include <cstdlib>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

ScenarioTask fragment(ScriptExecutionContext)
{
    co_return;
}

ScenarioDefinition makeDefinition()
{
    return {
        "readiness", 1,
        {"start", "choice", "yes", "no"},
        ScenarioGraphMetadata{
            {"start"},
            {{"start", "choice", true},
             {"choice", "yes", true},
             {"choice", "no", true}},
            {"yes", "no"}}
    };
}

void registerFactories(ScenarioRegistry& registry)
{
    for (const auto* id : {"start", "choice", "yes", "no"})
        require(registry.registerFragmentFactory(
            "readiness", 1, id, &fragment)
            == ScenarioFragmentRegistrationStatus::Registered);
}

std::vector<ScenarioTransitionSignal> completeSignals()
{
    ScenarioWaitResolutionInput first;
    first.events.push_back("begin");
    ScenarioWaitResolutionInput yes;
    yes.choices.push_back({"", "answer", "yes"});
    ScenarioWaitResolutionInput no;
    no.choices.push_back({"", "answer", "no"});
    return {
        {"start", "choice", first},
        {"choice", "yes", yes},
        {"choice", "no", no}
    };
}

void testCompletePlanIsReady()
{
    auto definition = makeDefinition();
    ScenarioRegistry registry;
    require(registry.registerScenario(definition) == ScenarioRegistrationStatus::Registered);
    registerFactories(registry);
    const auto signals = completeSignals();
    const auto generation = ScenarioGraphPathGenerator{}.generate(definition, signals);
    const auto report = ScenarioTestReadinessAnalyzer{}.analyze(
        *registry.find("readiness", 1), registry, signals, generation);
    require(report.ready());
    require(report.registeredFactoryCount == 4);
    require(report.requiredSignalTransitionCount == 3);
    require(report.boundSignalTransitionCount == 3);
    require(report.generatedPathCount > 0);
    require(!report.hasBlockingIssues());
}

void testMissingFactoriesAndSignalBindingsAreBlocking()
{
    auto definition = makeDefinition();
    ScenarioRegistry registry;
    require(registry.registerScenario(definition) == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "readiness", 1, "start", &fragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    const auto generation = ScenarioGraphPathGenerator{}.generate(definition);
    const auto report = ScenarioTestReadinessAnalyzer{}.analyze(
        *registry.find("readiness", 1), registry, {}, generation);
    require(report.status == ScenarioTestReadinessStatus::Incomplete);
    require(report.registeredFactoryCount == 1);
    require(report.requiredSignalTransitionCount == 3);
    require(report.boundSignalTransitionCount == 0);

    std::size_t missingFactories = 0;
    std::size_t missingSignals = 0;
    for (const auto& issue : report.issues)
    {
        missingFactories += issue.code == ScenarioTestReadinessIssueCode::MissingFragmentFactory;
        missingSignals += issue.code == ScenarioTestReadinessIssueCode::MissingSignalBinding;
    }
    require(missingFactories == 3);
    require(missingSignals == 3);
}

void testCyclesAreWarningsNotBlocking()
{
    auto definition = makeDefinition();
    definition.graph->transitions.push_back({"no", "choice", false});
    ScenarioRegistry registry;
    require(registry.registerScenario(definition) == ScenarioRegistrationStatus::Registered);
    registerFactories(registry);
    const auto signals = completeSignals();
    const auto generation = ScenarioGraphPathGenerator{}.generate(definition, signals);
    const auto report = ScenarioTestReadinessAnalyzer{}.analyze(
        *registry.find("readiness", 1), registry, signals, generation);
    bool foundCycle = false;
    for (const auto& issue : report.issues)
        foundCycle |= issue.code == ScenarioTestReadinessIssueCode::CycleDetected
            && !issue.blocking;
    require(foundCycle);
    require(report.ready());
}

void testTruncatedGenerationIsNotReportedReady()
{
    auto definition = makeDefinition();
    ScenarioRegistry registry;
    require(registry.registerScenario(definition) == ScenarioRegistrationStatus::Registered);
    registerFactories(registry);
    const auto signals = completeSignals();
    const auto generation = ScenarioGraphPathGenerator{}.generate(definition, signals, 1);
    require(generation.truncated);
    const auto report = ScenarioTestReadinessAnalyzer{}.analyze(
        *registry.find("readiness", 1), registry, signals, generation);
    require(!report.ready());
    bool foundTruncation = false;
    for (const auto& issue : report.issues)
        foundTruncation |= issue.code == ScenarioTestReadinessIssueCode::PathGenerationTruncated;
    require(foundTruncation);
}

void testRejectsMismatchedDefinitionOrFailedGeneration()
{
    auto definition = makeDefinition();
    ScenarioRegistry registry;
    require(registry.registerScenario(definition) == ScenarioRegistrationStatus::Registered);
    registerFactories(registry);
    ScenarioGraphPathGenerationResult failed;
    const auto report = ScenarioTestReadinessAnalyzer{}.analyze(
        *registry.find("readiness", 1), registry, {}, failed);
    require(report.status == ScenarioTestReadinessStatus::InvalidInput);
}
}

int main()
{
    testCompletePlanIsReady();
    testMissingFactoriesAndSignalBindingsAreBlocking();
    testCyclesAreWarningsNotBlocking();
    testTruncatedGenerationIsNotReportedReady();
    testRejectsMismatchedDefinitionOrFailedGeneration();
}
