#include "ScenarioTestReadinessAnalyzer.h"

#include <algorithm>
#include <set>
#include <string>
#include <utility>

bool ScenarioTestReadinessReport::hasBlockingIssues() const noexcept
{
    return std::any_of(
        issues.begin(), issues.end(),
        [](const ScenarioTestReadinessIssue& issue)
        {
            return issue.blocking;
        });
}

ScenarioTestReadinessReport ScenarioTestReadinessAnalyzer::analyze(
    const ScenarioDefinition& definition,
    const ScenarioRegistry& registry,
    const std::vector<ScenarioTransitionSignal>& signals,
    const ScenarioGraphPathGenerationResult& generation) const
{
    ScenarioTestReadinessReport report;
    report.scenarioId = definition.scenarioId;
    report.version = definition.version;
    report.declaredFragmentCount = definition.fragmentIds.size();
    report.generatedPathCount = generation.paths.size();

    const auto* registered =
        registry.find(definition.scenarioId, definition.version);
    if (definition.scenarioId.empty() || definition.version == 0
        || !definition.graph || !generation.succeeded() || !registered
        || registered->fragmentIds != definition.fragmentIds
        || !registered->graph
        || registered->graph->entryFragmentIds != definition.graph->entryFragmentIds
        || registered->graph->terminalFragmentIds != definition.graph->terminalFragmentIds
        || registered->graph->transitions.size() != definition.graph->transitions.size())
        return report;

    for (std::size_t i = 0; i < definition.graph->transitions.size(); ++i)
    {
        const auto& expected = definition.graph->transitions[i];
        const auto& actual = registered->graph->transitions[i];
        if (expected.fromFragmentId != actual.fromFragmentId
            || expected.toFragmentId != actual.toFragmentId
            || expected.requiresSignal != actual.requiresSignal)
            return report;
    }

    for (const auto& fragment : definition.fragmentIds)
    {
        if (registry.hasFactory(definition.scenarioId, definition.version, fragment))
            ++report.registeredFactoryCount;
        else
            report.issues.push_back({
                ScenarioTestReadinessIssueCode::MissingFragmentFactory,
                {fragment},
                "No C++ factory is registered for this fragment",
                true});
    }

    std::set<std::pair<std::string, std::string>> boundEdges;
    for (const auto& signal : signals)
        boundEdges.emplace(signal.fromFragmentId, signal.toFragmentId);

    for (const auto& edge : definition.graph->transitions)
    {
        if (!edge.requiresSignal)
            continue;

        ++report.requiredSignalTransitionCount;
        const auto key = std::make_pair(edge.fromFragmentId, edge.toFragmentId);
        if (boundEdges.contains(key))
            ++report.boundSignalTransitionCount;
        else
            report.issues.push_back({
                ScenarioTestReadinessIssueCode::MissingSignalBinding,
                {edge.fromFragmentId, edge.toFragmentId},
                "Transition requires an external signal but has no test binding",
                true});
    }

    for (const auto& edge : generation.unreachableTransitions)
        report.issues.push_back({
            ScenarioTestReadinessIssueCode::UnreachableTransition,
            {edge.fromFragmentId, edge.toFragmentId},
            "Transition cannot be reached from any declared entry",
            true});

    for (const auto& terminal : generation.unreachableTerminalFragmentIds)
        report.issues.push_back({
            ScenarioTestReadinessIssueCode::UnreachableTerminal,
            {terminal},
            "Terminal fragment cannot be reached from any declared entry",
            true});

    const auto graphAnalysis = ScenarioGraphAnalyzer{}.analyze(definition);
    for (const auto& diagnostic : graphAnalysis.diagnostics)
    {
        if (diagnostic.code == ScenarioGraphDiagnosticCode::CycleDetected)
            report.issues.push_back({
                ScenarioTestReadinessIssueCode::CycleDetected,
                diagnostic.fragmentIds,
                diagnostic.message,
                false});
        else if (diagnostic.code != ScenarioGraphDiagnosticCode::GraphMetadataMissing)
            report.issues.push_back({
                ScenarioTestReadinessIssueCode::GraphDiagnostic,
                diagnostic.fragmentIds,
                diagnostic.message,
                true});
    }

    if (generation.paths.empty())
        report.issues.push_back({
            ScenarioTestReadinessIssueCode::NoGeneratedPaths, {},
            "No validation paths were generated",
            true});

    if (generation.truncated)
        report.issues.push_back({
            ScenarioTestReadinessIssueCode::PathGenerationTruncated, {},
            "Path generation reached its configured limit; completeness is unknown",
            true});

    report.status = report.hasBlockingIssues()
        ? ScenarioTestReadinessStatus::Incomplete
        : ScenarioTestReadinessStatus::Ready;
    return report;
}
