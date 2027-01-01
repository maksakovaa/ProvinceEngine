#include "ScenarioValidationSuiteJsonExporter.h"

#include <nlohmann/json.hpp>

#include <string_view>

namespace
{
using Json = nlohmann::json;

const char* statusName(ScenarioValidationStatus status)
{
    switch (status)
    {
    case ScenarioValidationStatus::Passed: return "passed";
    case ScenarioValidationStatus::PartialWaiting: return "partial_waiting";
    case ScenarioValidationStatus::InvalidDefinition: return "invalid_definition";
    case ScenarioValidationStatus::GraphMismatch: return "graph_mismatch";
    case ScenarioValidationStatus::InstructionBudgetExceeded: return "instruction_budget_exceeded";
    case ScenarioValidationStatus::RuntimeFailed: return "runtime_failed";
    case ScenarioValidationStatus::IncompleteCoverage: return "incomplete_coverage";
    }
    return "invalid_definition";
}

const char* runStatusName(ScenarioRunStatus status)
{
    switch (status)
    {
    case ScenarioRunStatus::Waiting: return "waiting";
    case ScenarioRunStatus::Completed: return "completed";
    case ScenarioRunStatus::InstructionBudgetExhausted: return "instruction_budget_exhausted";
    case ScenarioRunStatus::InvalidInstance: return "invalid_instance";
    case ScenarioRunStatus::InvalidExecutionState: return "invalid_execution_state";
    case ScenarioRunStatus::MissingScenario: return "missing_scenario";
    case ScenarioRunStatus::MissingFragmentFactory: return "missing_fragment_factory";
    case ScenarioRunStatus::InvalidInstruction: return "invalid_instruction";
    case ScenarioRunStatus::Failed: return "failed";
    case ScenarioRunStatus::InvalidInstructionReference: return "invalid_instruction_reference";
    }
    return "invalid_instance";
}

const char* traceKindName(ScenarioTraceEventKind kind)
{
    switch (kind)
    {
    case ScenarioTraceEventKind::Continue: return "continue";
    case ScenarioTraceEventKind::WaitForChoice: return "wait_for_choice";
    case ScenarioTraceEventKind::WaitForContinue: return "wait_for_continue";
    case ScenarioTraceEventKind::WaitForGameTime: return "wait_for_game_time";
    case ScenarioTraceEventKind::WaitForEvent: return "wait_for_event";
    case ScenarioTraceEventKind::Call: return "call";
    case ScenarioTraceEventKind::Return: return "return";
    case ScenarioTraceEventKind::Complete: return "complete";
    case ScenarioTraceEventKind::CoroutineCompleted: return "coroutine_completed";
    }
    return "continue";
}

const char* graphCodeName(ScenarioGraphDiagnosticCode code)
{
    switch (code)
    {
    case ScenarioGraphDiagnosticCode::GraphMetadataMissing: return "graph_metadata_missing";
    case ScenarioGraphDiagnosticCode::UnknownEntryFragment: return "unknown_entry_fragment";
    case ScenarioGraphDiagnosticCode::UnknownTransitionSource: return "unknown_transition_source";
    case ScenarioGraphDiagnosticCode::UnknownTransitionTarget: return "unknown_transition_target";
    case ScenarioGraphDiagnosticCode::UnknownTerminalFragment: return "unknown_terminal_fragment";
    case ScenarioGraphDiagnosticCode::UnreachableFragment: return "unreachable_fragment";
    case ScenarioGraphDiagnosticCode::CycleDetected: return "cycle_detected";
    case ScenarioGraphDiagnosticCode::NoReachableTerminal: return "no_reachable_terminal";
    }
    return "graph_metadata_missing";
}

const char* traceCodeName(ScenarioTraceDiagnosticCode code)
{
    return code == ScenarioTraceDiagnosticCode::ObservedTransitionNotDeclared
        ? "observed_transition_not_declared" : "declared_transition_not_observed";
}

Json coverageJson(const ScenarioCoverageReport& report)
{
    Json result{
        {"scenarioId", report.scenarioId}, {"version", report.version},
        {"observedFragmentCount", report.observedFragmentCount},
        {"totalFragmentCount", report.totalFragmentCount},
        {"fragmentCoveragePercent", report.fragmentCoveragePercent},
        {"observedTransitionCount", report.observedTransitionCount},
        {"totalTransitionCount", report.totalTransitionCount},
        {"transitionCoveragePercent", report.transitionCoveragePercent},
        {"fragments", Json::array()}, {"transitions", Json::array()}
    };
    for (const auto& fragment : report.fragments)
        result["fragments"].push_back({{"id", fragment.fragmentId},
            {"executionCount", fragment.executionCount}, {"observed", fragment.observed()}});
    for (const auto& transition : report.transitions)
        result["transitions"].push_back({{"from", transition.fromFragmentId},
            {"to", transition.toFragmentId}, {"executionCount", transition.executionCount},
            {"observed", transition.observed()}});
    return result;
}
}

std::string ScenarioValidationSuiteJsonExporter::exportReport(
    const ScenarioValidationSuiteReport& report) const
{
    Json root{
        {"formatVersion", 1},
        {"summary", {
            {"scenarioCount", report.scenarios.size()},
            {"passedCount", report.passedCount},
            {"partialWaitingCount", report.partialWaitingCount},
            {"invalidDefinitionCount", report.invalidDefinitionCount},
            {"graphMismatchCount", report.graphMismatchCount},
            {"instructionBudgetExceededCount", report.instructionBudgetExceededCount},
            {"runtimeFailedCount", report.runtimeFailedCount},
            {"incompleteCoverageCount", report.incompleteCoverageCount},
            {"allPassed", report.allPassed()}
        }},
        {"scenarios", Json::array()}
    };

    for (const auto& entry : report.scenarios)
    {
        const auto& validation = entry.validation;
        Json item{
            {"scenarioId", entry.scenarioId}, {"version", entry.version},
            {"status", statusName(validation.status)},
            {"coverageComplete", validation.coverageComplete()},
            {"coverage", coverageJson(validation.coverage)},
            {"observedTerminalFragmentIds", validation.observedTerminalFragmentIds},
            {"missingTerminalFragmentIds", validation.missingTerminalFragmentIds},
            {"graphDiagnostics", Json::array()},
            {"traceDiagnostics", Json::array()},
            {"entries", Json::array()},
            {"trace", Json::array()}
        };
        for (const auto& diagnostic : validation.graphAnalysis.diagnostics)
            item["graphDiagnostics"].push_back({
                {"code", graphCodeName(diagnostic.code)},
                {"fragmentIds", diagnostic.fragmentIds},
                {"message", diagnostic.message}
            });
        for (const auto& diagnostic : validation.traceComparison.diagnostics)
            item["traceDiagnostics"].push_back({
                {"code", traceCodeName(diagnostic.code)},
                {"from", diagnostic.fromFragmentId}, {"to", diagnostic.toFragmentId},
                {"observationCount", diagnostic.observationCount},
                {"message", diagnostic.message}
            });
        for (const auto& entryResult : validation.entries)
            item["entries"].push_back({
                {"pathId", entryResult.pathId},
                {"entryFragmentId", entryResult.entryFragmentId},
                {"runStatus", runStatusName(entryResult.runStatus)},
                {"instructionsProcessed", entryResult.instructionsProcessed}
            });
        for (const auto& event : validation.trace)
            item["trace"].push_back({
                {"kind", traceKindName(event.kind)}, {"instanceId", event.instanceId},
                {"sourceScenarioId", event.sourceScenarioId},
                {"sourceVersion", event.sourceVersion},
                {"sourceFragmentId", event.sourceFragmentId},
                {"targetScenarioId", event.targetScenarioId},
                {"targetVersion", event.targetVersion},
                {"targetFragmentId", event.targetFragmentId},
                {"signalId", event.signalId}
            });
        root["scenarios"].push_back(std::move(item));
    }
    return root.dump(2);
}
