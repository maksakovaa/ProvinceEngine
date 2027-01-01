#include "ScenarioValidationRunner.h"

#include <algorithm>
#include <optional>
#include <set>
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

bool isTerminalEvent(ScenarioTraceEventKind kind)
{
    return kind == ScenarioTraceEventKind::Complete
        || kind == ScenarioTraceEventKind::CoroutineCompleted
        || kind == ScenarioTraceEventKind::Return;
}

void bindPlayerSignals(
    ScenarioWaitResolutionInput& signals,
    const std::string& instanceId)
{
    for (auto& choice : signals.choices)
    {
        if (choice.instanceId.empty())
            choice.instanceId = instanceId;
    }
    for (auto& continueInstanceId : signals.continueInstanceIds)
    {
        if (continueInstanceId.empty())
            continueInstanceId = instanceId;
    }
}

bool validPaths(const std::vector<ScenarioValidationPath>& paths)
{
    std::set<std::string> ids;
    for (const auto& path : paths)
    {
        if (path.pathId.empty() || !ids.insert(path.pathId).second)
            return false;
    }
    return true;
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
        || !validPaths(options.paths)
        || !std::all_of(
            options.paths.begin(), options.paths.end(),
            [&](const ScenarioValidationPath& path)
            {
                return path.entryFragmentId.empty()
                    || std::find(
                        definition.graph->entryFragmentIds.begin(),
                        definition.graph->entryFragmentIds.end(),
                        path.entryFragmentId)
                        != definition.graph->entryFragmentIds.end();
            })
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

    std::vector<ScenarioValidationPath> paths = options.paths;
    if (paths.empty())
        paths.push_back({"default", std::move(options.resumeSignals)});

    ScenarioExecutionCoordinator coordinator{registry};
    bool anyWaiting = false;
    bool anyBudgetExceeded = false;
    bool anyRuntimeFailure = false;

    for (const auto& path : paths)
    {
        for (std::size_t i = 0; i < definition.graph->entryFragmentIds.size(); ++i)
        {
            const auto& entryFragment = definition.graph->entryFragmentIds[i];
            if (!path.entryFragmentId.empty()
                && path.entryFragmentId != entryFragment)
                continue;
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

            ScenarioValidationEntryResult entryResult;
            entryResult.pathId = path.pathId;
            entryResult.entryFragmentId = entryFragment;
            std::size_t remainingBudget = options.instructionBudgetPerEntry;

            ScenarioExecutionInput startInput;
            startInput.runnableInstanceIds.push_back(instanceId);
            auto execution = coordinator.process(
                isolatedState, startInput, 1, remainingBudget);

            const auto collectExecution = [&](const ScenarioExecutionResult& cycle)
            {
                entryResult.instructionsProcessed += cycle.instructionsProcessed;
                entryResult.trace.insert(
                    entryResult.trace.end(), cycle.trace.begin(), cycle.trace.end());
                remainingBudget -= std::min(remainingBudget, cycle.instructionsProcessed);
                if (!cycle.runs.empty())
                    entryResult.runStatus = cycle.runs.back().status;
            };
            collectExecution(execution);

            for (const auto& scriptedSignals : path.resumeSignals)
            {
                if (entryResult.runStatus != ScenarioRunStatus::Waiting
                    || remainingBudget == 0)
                    break;

                ScenarioExecutionInput resumeInput;
                resumeInput.signals = scriptedSignals;
                bindPlayerSignals(resumeInput.signals, instanceId);
                execution = coordinator.process(
                    isolatedState, resumeInput, 1, remainingBudget);
                collectExecution(execution);

                // A scripted continue batch may represent several explicit
                // confirmations (one per line). Drain the scheduler's
                // bounded deferred requests in order before moving to the
                // next scripted signal batch.
                while (!execution.scheduling.deferred.empty()
                    && remainingBudget > 0)
                {
                    ScenarioExecutionInput deferredInput;
                    deferredInput.deferredResumeRequests =
                        std::move(execution.scheduling.deferred);
                    execution = coordinator.process(
                        isolatedState, deferredInput, 1, remainingBudget);
                    collectExecution(execution);
                }
            }

            result.trace.insert(
                result.trace.end(), entryResult.trace.begin(), entryResult.trace.end());

            anyWaiting = anyWaiting || entryResult.runStatus == ScenarioRunStatus::Waiting;
            anyBudgetExceeded = anyBudgetExceeded
                || entryResult.runStatus == ScenarioRunStatus::InstructionBudgetExhausted
                || (entryResult.runStatus == ScenarioRunStatus::Waiting
                    && remainingBudget == 0);
            anyRuntimeFailure = anyRuntimeFailure
                || (entryResult.runStatus != ScenarioRunStatus::Completed
                    && entryResult.runStatus != ScenarioRunStatus::Waiting
                    && entryResult.runStatus != ScenarioRunStatus::InstructionBudgetExhausted);

            result.entries.push_back(std::move(entryResult));
        }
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

    result.coverage = ScenarioCoverageAnalyzer{}.analyze(definition, result.trace);

    std::set<std::string> observedTerminals;
    for (const auto& event : result.trace)
    {
        if (event.sourceScenarioId == definition.scenarioId
            && event.sourceVersion == definition.version
            && isTerminalEvent(event.kind)
            && std::find(
                definition.graph->terminalFragmentIds.begin(),
                definition.graph->terminalFragmentIds.end(),
                event.sourceFragmentId) != definition.graph->terminalFragmentIds.end())
            observedTerminals.insert(event.sourceFragmentId);
    }
    result.observedTerminalFragmentIds.assign(
        observedTerminals.begin(), observedTerminals.end());
    for (const auto& terminal : definition.graph->terminalFragmentIds)
    {
        if (!observedTerminals.contains(terminal))
            result.missingTerminalFragmentIds.push_back(terminal);
    }

    if (anyRuntimeFailure)
        result.status = ScenarioValidationStatus::RuntimeFailed;
    else if (undeclaredTransition)
        result.status = ScenarioValidationStatus::GraphMismatch;
    else if (anyBudgetExceeded)
        result.status = ScenarioValidationStatus::InstructionBudgetExceeded;
    else if (anyWaiting)
        result.status = ScenarioValidationStatus::PartialWaiting;
    else if (options.requireCompleteCoverage && !result.coverageComplete())
        result.status = ScenarioValidationStatus::IncompleteCoverage;
    else
        result.status = ScenarioValidationStatus::Passed;

    return result;
}
