#include "ScenarioTraceAnalyzer.h"

#include <map>
#include <set>
#include <utility>

namespace
{
using Edge = std::pair<std::string, std::string>;

bool isOrdinaryTransition(ScenarioTraceEventKind kind)
{
    return kind == ScenarioTraceEventKind::Continue
        || kind == ScenarioTraceEventKind::WaitForChoice
        || kind == ScenarioTraceEventKind::WaitForGameTime
        || kind == ScenarioTraceEventKind::WaitForEvent;
}
}

ScenarioTraceComparison ScenarioTraceAnalyzer::compare(
    const ScenarioDefinition& definition,
    const ScenarioExecutionTrace& trace) const
{
    ScenarioTraceComparison result;
    result.scenarioId = definition.scenarioId;
    result.version = definition.version;

    if (!definition.graph)
        return result;

    std::set<Edge> declared;
    for (const auto& edge : definition.graph->transitions)
        declared.emplace(edge.fromFragmentId, edge.toFragmentId);

    std::map<Edge, std::size_t> observed;
    for (const auto& event : trace)
    {
        const bool originatesHere = event.sourceScenarioId == definition.scenarioId
            && event.sourceVersion == definition.version;
        const bool returnsHere = event.kind == ScenarioTraceEventKind::Return
            && event.targetScenarioId == definition.scenarioId
            && event.targetVersion == definition.version;
        if (originatesHere || returnsHere)
        {
            if (isOrdinaryTransition(event.kind)
                && event.targetScenarioId == definition.scenarioId
                && event.targetVersion == definition.version)
            {
                ++observed[{event.sourceFragmentId, event.targetFragmentId}];
                ++result.ordinaryTransitionsObserved;
                if (event.kind == ScenarioTraceEventKind::WaitForChoice
                    || event.kind == ScenarioTraceEventKind::WaitForGameTime
                    || event.kind == ScenarioTraceEventKind::WaitForEvent)
                    ++result.waitsObserved;
            }
            else if (event.kind == ScenarioTraceEventKind::Call)
                ++result.callsObserved;
            else if (event.kind == ScenarioTraceEventKind::Return)
                ++result.returnsObserved;
            else if (event.kind == ScenarioTraceEventKind::Complete
                     || event.kind == ScenarioTraceEventKind::CoroutineCompleted)
                ++result.completionsObserved;
        }
    }

    for (const auto& [edge, count] : observed)
    {
        if (!declared.contains(edge))
            result.diagnostics.push_back({
                ScenarioTraceDiagnosticCode::ObservedTransitionNotDeclared,
                edge.first, edge.second, count,
                "Runtime observed a transition absent from the declared graph"});
    }

    for (const auto& edge : declared)
    {
        if (!observed.contains(edge))
            result.diagnostics.push_back({
                ScenarioTraceDiagnosticCode::DeclaredTransitionNotObserved,
                edge.first, edge.second, 0,
                "Declared transition has not been observed in the supplied trace"});
    }

    for (const auto& event : trace)
    {
        const bool originatesHere = event.sourceScenarioId == definition.scenarioId
            && event.sourceVersion == definition.version;
        const bool returnsHere = event.kind == ScenarioTraceEventKind::Return
            && event.targetScenarioId == definition.scenarioId
            && event.targetVersion == definition.version;
        if (!originatesHere && !returnsHere)
            continue;
        if (event.kind == ScenarioTraceEventKind::Call)
            result.diagnostics.push_back({
                ScenarioTraceDiagnosticCode::ObservedCall,
                event.sourceFragmentId, event.targetFragmentId, 1,
                "Call observed; it is tracked separately from ordinary transitions"});
        else if (event.kind == ScenarioTraceEventKind::Return)
            result.diagnostics.push_back({
                ScenarioTraceDiagnosticCode::ObservedReturn,
                event.sourceFragmentId, event.targetFragmentId, 1,
                "Return observed; it is tracked separately from ordinary transitions"});
        else if (event.kind == ScenarioTraceEventKind::WaitForChoice
                 || event.kind == ScenarioTraceEventKind::WaitForGameTime
                 || event.kind == ScenarioTraceEventKind::WaitForEvent)
            result.diagnostics.push_back({
                ScenarioTraceDiagnosticCode::ObservedWait,
                event.sourceFragmentId, event.targetFragmentId, 1,
                "Wait instruction observed"});
        else if (event.kind == ScenarioTraceEventKind::Complete
                 || event.kind == ScenarioTraceEventKind::CoroutineCompleted)
            result.diagnostics.push_back({
                ScenarioTraceDiagnosticCode::ObservedCompletion,
                event.sourceFragmentId, {}, 1,
                "Scenario completion observed"});
    }

    return result;
}
