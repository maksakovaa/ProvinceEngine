#include "ScenarioValidationSuiteJsonLoader.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
using Json = nlohmann::json;

template<class T>
T required(const Json& value, const char* key)
{
    if (!value.is_object() || !value.contains(key))
        throw std::runtime_error(std::string("Missing field: ") + key);
    return value.at(key).get<T>();
}

std::size_t count(const Json& value, const char* key)
{
    const auto n = required<std::uint64_t>(value, key);
    if (n > std::numeric_limits<std::size_t>::max())
        throw std::runtime_error(std::string("Count is out of range: ") + key);
    return static_cast<std::size_t>(n);
}

ScenarioValidationStatus validationStatus(const std::string& value)
{
    if (value == "passed") return ScenarioValidationStatus::Passed;
    if (value == "partial_waiting") return ScenarioValidationStatus::PartialWaiting;
    if (value == "invalid_definition") return ScenarioValidationStatus::InvalidDefinition;
    if (value == "graph_mismatch") return ScenarioValidationStatus::GraphMismatch;
    if (value == "instruction_budget_exceeded") return ScenarioValidationStatus::InstructionBudgetExceeded;
    if (value == "runtime_failed") return ScenarioValidationStatus::RuntimeFailed;
    if (value == "incomplete_coverage") return ScenarioValidationStatus::IncompleteCoverage;
    throw std::runtime_error("Unknown validation status: " + value);
}

ScenarioRunStatus runStatus(const std::string& value)
{
    if (value == "waiting") return ScenarioRunStatus::Waiting;
    if (value == "completed") return ScenarioRunStatus::Completed;
    if (value == "instruction_budget_exhausted") return ScenarioRunStatus::InstructionBudgetExhausted;
    if (value == "invalid_instance") return ScenarioRunStatus::InvalidInstance;
    if (value == "invalid_execution_state") return ScenarioRunStatus::InvalidExecutionState;
    if (value == "missing_scenario") return ScenarioRunStatus::MissingScenario;
    if (value == "missing_fragment_factory") return ScenarioRunStatus::MissingFragmentFactory;
    if (value == "invalid_instruction") return ScenarioRunStatus::InvalidInstruction;
    if (value == "failed") return ScenarioRunStatus::Failed;
    if (value == "invalid_instruction_reference") return ScenarioRunStatus::InvalidInstructionReference;
    throw std::runtime_error("Unknown run status: " + value);
}

ScenarioTraceEventKind traceKind(const std::string& value)
{
    if (value == "continue") return ScenarioTraceEventKind::Continue;
    if (value == "wait_for_choice") return ScenarioTraceEventKind::WaitForChoice;
    if (value == "wait_for_continue") return ScenarioTraceEventKind::WaitForContinue;
    if (value == "wait_for_game_time") return ScenarioTraceEventKind::WaitForGameTime;
    if (value == "wait_for_event") return ScenarioTraceEventKind::WaitForEvent;
    if (value == "call") return ScenarioTraceEventKind::Call;
    if (value == "return") return ScenarioTraceEventKind::Return;
    if (value == "complete") return ScenarioTraceEventKind::Complete;
    if (value == "coroutine_completed") return ScenarioTraceEventKind::CoroutineCompleted;
    throw std::runtime_error("Unknown trace event kind: " + value);
}

ScenarioGraphDiagnosticCode graphCode(const std::string& value)
{
    if (value == "graph_metadata_missing") return ScenarioGraphDiagnosticCode::GraphMetadataMissing;
    if (value == "unknown_entry_fragment") return ScenarioGraphDiagnosticCode::UnknownEntryFragment;
    if (value == "unknown_transition_source") return ScenarioGraphDiagnosticCode::UnknownTransitionSource;
    if (value == "unknown_transition_target") return ScenarioGraphDiagnosticCode::UnknownTransitionTarget;
    if (value == "unknown_terminal_fragment") return ScenarioGraphDiagnosticCode::UnknownTerminalFragment;
    if (value == "unreachable_fragment") return ScenarioGraphDiagnosticCode::UnreachableFragment;
    if (value == "cycle_detected") return ScenarioGraphDiagnosticCode::CycleDetected;
    if (value == "no_reachable_terminal") return ScenarioGraphDiagnosticCode::NoReachableTerminal;
    throw std::runtime_error("Unknown graph diagnostic code: " + value);
}

ScenarioTraceDiagnosticCode traceCode(const std::string& value)
{
    if (value == "observed_transition_not_declared")
        return ScenarioTraceDiagnosticCode::ObservedTransitionNotDeclared;
    if (value == "declared_transition_not_observed")
        return ScenarioTraceDiagnosticCode::DeclaredTransitionNotObserved;
    throw std::runtime_error("Unknown trace diagnostic code: " + value);
}

void readCoverage(const Json& json, ScenarioCoverageReport& result)
{
    result.scenarioId = required<std::string>(json, "scenarioId");
    result.version = required<std::uint32_t>(json, "version");
    result.observedFragmentCount = count(json, "observedFragmentCount");
    result.totalFragmentCount = count(json, "totalFragmentCount");
    result.fragmentCoveragePercent = required<double>(json, "fragmentCoveragePercent");
    result.observedTransitionCount = count(json, "observedTransitionCount");
    result.totalTransitionCount = count(json, "totalTransitionCount");
    result.transitionCoveragePercent = required<double>(json, "transitionCoveragePercent");
    if (!std::isfinite(result.fragmentCoveragePercent)
        || !std::isfinite(result.transitionCoveragePercent)
        || result.fragmentCoveragePercent < 0.0 || result.fragmentCoveragePercent > 100.0
        || result.transitionCoveragePercent < 0.0 || result.transitionCoveragePercent > 100.0)
        throw std::runtime_error("Coverage percentages must be finite values from 0 to 100");

    const auto& fragments = json.at("fragments");
    const auto& transitions = json.at("transitions");
    if (!fragments.is_array() || !transitions.is_array())
        throw std::runtime_error("Coverage fragments and transitions must be arrays");
    for (const auto& item : fragments)
    {
        ScenarioFragmentCoverage fragment;
        fragment.fragmentId = required<std::string>(item, "id");
        fragment.executionCount = count(item, "executionCount");
        if (fragment.fragmentId.empty()
            || required<bool>(item, "observed") != fragment.observed())
            throw std::runtime_error("Invalid fragment coverage entry");
        result.fragments.push_back(std::move(fragment));
    }
    for (const auto& item : transitions)
    {
        ScenarioTransitionCoverage transition;
        transition.fromFragmentId = required<std::string>(item, "from");
        transition.toFragmentId = required<std::string>(item, "to");
        transition.executionCount = count(item, "executionCount");
        if (transition.fromFragmentId.empty() || transition.toFragmentId.empty()
            || required<bool>(item, "observed") != transition.observed())
            throw std::runtime_error("Invalid transition coverage entry");
        result.transitions.push_back(std::move(transition));
    }
    std::size_t observedFragments = 0;
    std::size_t observedTransitions = 0;
    for (std::size_t i = 0; i < result.fragments.size(); ++i)
    {
        if (result.fragments[i].observed())
            ++observedFragments;
        for (std::size_t j = i + 1; j < result.fragments.size(); ++j)
            if (result.fragments[i].fragmentId == result.fragments[j].fragmentId)
                throw std::runtime_error("Duplicate fragment coverage identifier");
    }
    for (std::size_t i = 0; i < result.transitions.size(); ++i)
    {
        if (result.transitions[i].observed())
            ++observedTransitions;
        for (std::size_t j = i + 1; j < result.transitions.size(); ++j)
            if (result.transitions[i].fromFragmentId == result.transitions[j].fromFragmentId
                && result.transitions[i].toFragmentId == result.transitions[j].toFragmentId)
                throw std::runtime_error("Duplicate transition coverage entry");
    }
    if (result.observedFragmentCount != observedFragments
        || result.observedTransitionCount != observedTransitions
        || result.observedFragmentCount > result.totalFragmentCount
        || result.observedTransitionCount > result.totalTransitionCount
        || result.fragments.size() != result.totalFragmentCount
        || result.transitions.size() != result.totalTransitionCount)
        throw std::runtime_error("Coverage counts do not match detailed coverage entries");
}

ScenarioValidationSuiteEntry readScenario(const Json& item)
{
    ScenarioValidationSuiteEntry entry;
    entry.scenarioId = required<std::string>(item, "scenarioId");
    entry.version = required<std::uint32_t>(item, "version");
    if (entry.scenarioId.empty() || entry.version == 0)
        throw std::runtime_error("Scenario identity is invalid");

    auto& validation = entry.validation;
    validation.status = validationStatus(required<std::string>(item, "status"));
    readCoverage(item.at("coverage"), validation.coverage);
    if (required<bool>(item, "coverageComplete") != validation.coverageComplete())
        throw std::runtime_error("coverageComplete does not match detailed coverage data");
    if (validation.coverage.scenarioId != entry.scenarioId
        || validation.coverage.version != entry.version)
        throw std::runtime_error("Scenario and coverage identities differ");

    const auto& observedTerminals = item.at("observedTerminalFragmentIds");
    const auto& missingTerminals = item.at("missingTerminalFragmentIds");
    if (!observedTerminals.is_array() || !missingTerminals.is_array())
        throw std::runtime_error("Terminal fragment collections must be arrays");
    validation.observedTerminalFragmentIds =
        observedTerminals.get<std::vector<std::string>>();
    validation.missingTerminalFragmentIds =
        missingTerminals.get<std::vector<std::string>>();

    validation.graphAnalysis.scenarioId = entry.scenarioId;
    validation.graphAnalysis.version = entry.version;
    for (const auto& diagnostic : item.at("graphDiagnostics"))
    {
        validation.graphAnalysis.diagnostics.push_back({
            graphCode(required<std::string>(diagnostic, "code")),
            required<std::vector<std::string>>(diagnostic, "fragmentIds"),
            required<std::string>(diagnostic, "message")});
    }
    validation.traceComparison.scenarioId = entry.scenarioId;
    validation.traceComparison.version = entry.version;
    for (const auto& diagnostic : item.at("traceDiagnostics"))
    {
        validation.traceComparison.diagnostics.push_back({
            traceCode(required<std::string>(diagnostic, "code")),
            required<std::string>(diagnostic, "from"),
            required<std::string>(diagnostic, "to"),
            count(diagnostic, "observationCount"),
            required<std::string>(diagnostic, "message")});
    }
    for (const auto& run : item.at("entries"))
    {
        ScenarioValidationEntryResult result;
        result.pathId = required<std::string>(run, "pathId");
        result.entryFragmentId = required<std::string>(run, "entryFragmentId");
        result.runStatus = runStatus(required<std::string>(run, "runStatus"));
        result.instructionsProcessed = count(run, "instructionsProcessed");
        validation.entries.push_back(std::move(result));
    }
    for (const auto& event : item.at("trace"))
    {
        ScenarioTraceEvent result;
        result.kind = traceKind(required<std::string>(event, "kind"));
        result.instanceId = required<std::string>(event, "instanceId");
        result.sourceScenarioId = required<std::string>(event, "sourceScenarioId");
        result.sourceVersion = required<std::uint32_t>(event, "sourceVersion");
        result.sourceFragmentId = required<std::string>(event, "sourceFragmentId");
        result.targetScenarioId = required<std::string>(event, "targetScenarioId");
        result.targetVersion = required<std::uint32_t>(event, "targetVersion");
        result.targetFragmentId = required<std::string>(event, "targetFragmentId");
        result.signalId = required<std::string>(event, "signalId");
        validation.trace.push_back(std::move(result));
    }
    return entry;
}
}

ScenarioValidationSuiteLoadResult ScenarioValidationSuiteJsonLoader::load(
    std::string_view document) const
{
    try
    {
        const Json root = Json::parse(document);
        if (!root.is_object())
            throw std::runtime_error("Root must be a JSON object");
        const auto version = required<std::uint32_t>(root, "formatVersion");
        if (version != 1)
            return {ScenarioValidationSuiteLoadStatus::UnsupportedVersion, {},
                    "Unsupported validation suite report format version"};

        const auto& scenarios = root.at("scenarios");
        if (!scenarios.is_array())
            throw std::runtime_error("scenarios must be an array");

        ScenarioValidationSuiteReport report;
        for (const auto& item : scenarios)
        {
            auto entry = readScenario(item);
            for (const auto& existing : report.scenarios)
                if (existing.scenarioId == entry.scenarioId
                    && existing.version == entry.version)
                    throw std::runtime_error("Duplicate scenario identity");
            switch (entry.validation.status)
            {
            case ScenarioValidationStatus::Passed: ++report.passedCount; break;
            case ScenarioValidationStatus::PartialWaiting: ++report.partialWaitingCount; break;
            case ScenarioValidationStatus::InvalidDefinition: ++report.invalidDefinitionCount; break;
            case ScenarioValidationStatus::GraphMismatch: ++report.graphMismatchCount; break;
            case ScenarioValidationStatus::InstructionBudgetExceeded: ++report.instructionBudgetExceededCount; break;
            case ScenarioValidationStatus::RuntimeFailed: ++report.runtimeFailedCount; break;
            case ScenarioValidationStatus::IncompleteCoverage: ++report.incompleteCoverageCount; break;
            }
            report.scenarios.push_back(std::move(entry));
        }

        const auto& summary = root.at("summary");
        if (count(summary, "scenarioCount") != report.scenarios.size()
            || count(summary, "passedCount") != report.passedCount
            || count(summary, "partialWaitingCount") != report.partialWaitingCount
            || count(summary, "invalidDefinitionCount") != report.invalidDefinitionCount
            || count(summary, "graphMismatchCount") != report.graphMismatchCount
            || count(summary, "instructionBudgetExceededCount") != report.instructionBudgetExceededCount
            || count(summary, "runtimeFailedCount") != report.runtimeFailedCount
            || count(summary, "incompleteCoverageCount") != report.incompleteCoverageCount
            || required<bool>(summary, "allPassed") != report.allPassed())
            throw std::runtime_error("Summary does not match scenario records");

        return {ScenarioValidationSuiteLoadStatus::Success, std::move(report), {}};
    }
    catch (const std::exception& error)
    {
        return {ScenarioValidationSuiteLoadStatus::InvalidDocument, {}, error.what()};
    }
}
