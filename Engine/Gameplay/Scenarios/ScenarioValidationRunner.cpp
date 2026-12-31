#include "ScenarioValidationRunner.h"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

namespace
{
bool sameGraph(
    const std::optional<ScenarioGraphMetadata>& lhs,
    const std::optional<ScenarioGraphMetadata>& rhs)
{
    if (lhs.has_value() != rhs.has_value())
        return false;
    if (!lhs)
        return true;
    if (lhs->entryFragmentIds != rhs->entryFragmentIds
        || lhs->terminalFragmentIds != rhs->terminalFragmentIds
        || lhs->transitions.size() != rhs->transitions.size())
        return false;
    for (std::size_t i = 0; i < lhs->transitions.size(); ++i)
    {
        if (lhs->transitions[i].fromFragmentId != rhs->transitions[i].fromFragmentId
            || lhs->transitions[i].toFragmentId != rhs->transitions[i].toFragmentId)
            return false;
    }
    return true;
}

std::string makeInstanceId(
    const ScenarioDefinition& definition,
    const GameState& state,
    std::size_t entryIndex)
{
    const std::string base = "__scenario_validation__/"
        + definition.scenarioId + "/" + std::to_string(definition.version)
        + "/" + std::to_string(entryIndex);
    std::string candidate = base;
    std::size_t suffix = 0;
    const auto exists = [&](const std::string& id)
    {
        return std::any_of(
            state.scenarios.instances.begin(), state.scenarios.instances.end(),
            [&](const ScenarioInstanceState& instance)
            {
                return instance.instanceId == id;
            });
    };
    while (exists(candidate))
        candidate = base + "/" + std::to_string(++suffix);
    return candidate;
}
}

ScenarioValidationResult ScenarioValidationRunner::validate(
    const ScenarioDefinition& definition,
    const ScenarioRegistry& registry,
    const GameState& initialState,
    ScenarioValidationOptions options) const
{
    ScenarioValidationResult result;
    result.graphAnalysis = ScenarioGraphAnalyzer{}.analyze(definition);
    result.traceComparison.scenarioId = definition.scenarioId;
    result.traceComparison.version = definition.version;

    const auto* registered = registry.find(definition.scenarioId, definition.version);
    if (!registered || registered->fragmentIds != definition.fragmentIds
        || !sameGraph(registered->graph, definition.graph)
        || !definition.graph || definition.graph->entryFragmentIds.empty()
        || result.graphAnalysis.hasErrors()
        || options.instructionBudgetPerEntry == 0
        || !std::all_of(
            definition.fragmentIds.begin(), definition.fragmentIds.end(),
            [&](const std::string& fragmentId)
            {
                return registry.hasFactory(
                    definition.scenarioId, definition.version, fragmentId);
            }))
    {
        result.status = ScenarioValidationStatus::InvalidDefinition;
        return result;
    }

    ScenarioExecutionCoordinator coordinator{registry};
    bool anyWaiting = false;
    bool anyBudgetExceeded = false;
    bool anyRuntimeFailure = false;

    for (std::size_t i = 0; i < definition.graph->entryFragmentIds.size(); ++i)
    {
        const auto& entryFragment = definition.graph->entryFragmentIds[i];
        if (!registry.hasFactory(definition.scenarioId, definition.version, entryFragment))
        {
            result.status = ScenarioValidationStatus::InvalidDefinition;
            return result;
        }

        GameState isolatedState = initialState;
        const std::string instanceId = makeInstanceId(definition, isolatedState, i);

        ScenarioInstanceState instance;
        instance.instanceId = instanceId;
        instance.scenarioId = definition.scenarioId;
        instance.scenarioVersion = definition.version;
        if (!instance.execution.push(ScriptFrame{
                definition.scenarioId, entryFragment, {}, {}, {}, definition.version}))
        {
            result.status = ScenarioValidationStatus::InvalidDefinition;
            return result;
        }
        isolatedState.scenarios.instances.push_back(std::move(instance));

        ScenarioExecutionInput input;
        input.runnableInstanceIds.push_back(instanceId);
        const auto execution = coordinator.process(
            isolatedState, input, 1, options.instructionBudgetPerEntry);

        ScenarioValidationEntryResult entryResult;
        entryResult.entryFragmentId = entryFragment;
        entryResult.trace = execution.trace;
        entryResult.instructionsProcessed = execution.instructionsProcessed;
        if (execution.runs.empty())
            entryResult.runStatus = ScenarioRunStatus::InvalidExecutionState;
        else
            entryResult.runStatus = execution.runs.front().status;

        anyWaiting = anyWaiting || entryResult.runStatus == ScenarioRunStatus::Waiting;
        anyBudgetExceeded = anyBudgetExceeded
            || entryResult.runStatus == ScenarioRunStatus::InstructionBudgetExhausted;
        anyRuntimeFailure = anyRuntimeFailure
            || (entryResult.runStatus != ScenarioRunStatus::Completed
                && entryResult.runStatus != ScenarioRunStatus::Waiting
                && entryResult.runStatus != ScenarioRunStatus::InstructionBudgetExhausted);

        result.trace.insert(
            result.trace.end(), entryResult.trace.begin(), entryResult.trace.end());
        result.entries.push_back(std::move(entryResult));
    }

    result.traceComparison = ScenarioTraceAnalyzer{}.compare(definition, result.trace);
    const bool undeclaredTransition = std::any_of(
        result.traceComparison.diagnostics.begin(),
        result.traceComparison.diagnostics.end(),
        [](const ScenarioTraceDiagnostic& diagnostic)
        {
            return diagnostic.code
                == ScenarioTraceDiagnosticCode::ObservedTransitionNotDeclared;
        });

    if (anyRuntimeFailure)
        result.status = ScenarioValidationStatus::RuntimeFailed;
    else if (undeclaredTransition)
        result.status = ScenarioValidationStatus::GraphMismatch;
    else if (anyBudgetExceeded)
        result.status = ScenarioValidationStatus::InstructionBudgetExceeded;
    else if (anyWaiting)
        result.status = ScenarioValidationStatus::PartialWaiting;
    else
        result.status = ScenarioValidationStatus::Passed;

    return result;
}
