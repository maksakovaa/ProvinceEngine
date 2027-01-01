#include "ScenarioCoverageAnalyzer.h"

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
        || kind == ScenarioTraceEventKind::WaitForContinue
        || kind == ScenarioTraceEventKind::WaitForGameTime
        || kind == ScenarioTraceEventKind::WaitForEvent;
}
}

ScenarioCoverageReport ScenarioCoverageAnalyzer::analyze(
    const ScenarioDefinition& definition,
    const ScenarioExecutionTrace& trace) const
{
    ScenarioCoverageReport report;
    report.scenarioId = definition.scenarioId;
    report.version = definition.version;

    std::map<std::string, std::size_t> fragmentCounts;
    for (const auto& fragmentId : definition.fragmentIds)
        fragmentCounts.emplace(fragmentId, 0);

    std::map<Edge, std::size_t> transitionCounts;
    if (definition.graph)
    {
        for (const auto& transition : definition.graph->transitions)
            transitionCounts.emplace(
                Edge{transition.fromFragmentId, transition.toFragmentId}, 0);
    }

    for (const auto& event : trace)
    {
        if (event.sourceScenarioId != definition.scenarioId
            || event.sourceVersion != definition.version)
            continue;

        if (const auto fragment = fragmentCounts.find(event.sourceFragmentId);
            fragment != fragmentCounts.end())
            ++fragment->second;

        if (isOrdinaryTransition(event.kind)
            && event.targetScenarioId == definition.scenarioId
            && event.targetVersion == definition.version)
        {
            const Edge edge{event.sourceFragmentId, event.targetFragmentId};
            if (const auto transition = transitionCounts.find(edge);
                transition != transitionCounts.end())
                ++transition->second;
        }
    }

    report.totalFragmentCount = fragmentCounts.size();
    report.fragments.reserve(fragmentCounts.size());
    for (const auto& [fragmentId, count] : fragmentCounts)
    {
        report.fragments.push_back({fragmentId, count});
        if (count > 0)
            ++report.observedFragmentCount;
    }

    report.totalTransitionCount = transitionCounts.size();
    report.transitions.reserve(transitionCounts.size());
    for (const auto& [edge, count] : transitionCounts)
    {
        report.transitions.push_back({edge.first, edge.second, count});
        if (count > 0)
            ++report.observedTransitionCount;
    }

    if (report.totalFragmentCount > 0)
    {
        report.fragmentCoveragePercent =
            100.0 * static_cast<double>(report.observedFragmentCount)
            / static_cast<double>(report.totalFragmentCount);
    }
    if (report.totalTransitionCount > 0)
    {
        report.transitionCoveragePercent =
            100.0 * static_cast<double>(report.observedTransitionCount)
            / static_cast<double>(report.totalTransitionCount);
    }

    return report;
}

std::vector<ScenarioCoverageReport> ScenarioCoverageAnalyzer::analyzeAll(
    const ScenarioRegistry& registry,
    const ScenarioExecutionTrace& trace) const
{
    std::vector<ScenarioCoverageReport> reports;
    reports.reserve(registry.definitions().size());
    for (const auto& [key, definition] : registry.definitions())
    {
        (void)key;
        reports.push_back(analyze(definition, trace));
    }
    return reports;
}
