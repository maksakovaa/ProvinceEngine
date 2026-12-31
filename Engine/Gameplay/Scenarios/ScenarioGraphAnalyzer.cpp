#include "ScenarioGraphAnalyzer.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

bool ScenarioGraphAnalysis::hasWarnings() const noexcept
{
    return std::any_of(diagnostics.begin(), diagnostics.end(),
        [](const ScenarioGraphDiagnostic& diagnostic)
        {
            return diagnostic.code == ScenarioGraphDiagnosticCode::GraphMetadataMissing
                || diagnostic.code == ScenarioGraphDiagnosticCode::UnreachableFragment
                || diagnostic.code == ScenarioGraphDiagnosticCode::CycleDetected
                || diagnostic.code == ScenarioGraphDiagnosticCode::NoReachableTerminal;
        });
}

bool ScenarioGraphAnalysis::hasErrors() const noexcept
{
    return std::any_of(diagnostics.begin(), diagnostics.end(),
        [](const ScenarioGraphDiagnostic& diagnostic)
        {
            return diagnostic.code == ScenarioGraphDiagnosticCode::UnknownEntryFragment
                || diagnostic.code == ScenarioGraphDiagnosticCode::UnknownTransitionSource
                || diagnostic.code == ScenarioGraphDiagnosticCode::UnknownTransitionTarget
                || diagnostic.code == ScenarioGraphDiagnosticCode::UnknownTerminalFragment;
        });
}

ScenarioGraphAnalysis ScenarioGraphAnalyzer::analyze(
    const ScenarioDefinition& definition) const
{
    ScenarioGraphAnalysis result{definition.scenarioId, definition.version, {}};
    if (!definition.graph)
    {
        result.diagnostics.push_back({
            ScenarioGraphDiagnosticCode::GraphMetadataMissing, {},
            "Scenario has no declared graph metadata"});
        return result;
    }

    const auto& graph = *definition.graph;
    const std::set<std::string> fragments(
        definition.fragmentIds.begin(), definition.fragmentIds.end());
    std::map<std::string, std::vector<std::string>> adjacency;
    for (const auto& fragment : definition.fragmentIds)
        adjacency.emplace(fragment, std::vector<std::string>{});

    for (const auto& entry : graph.entryFragmentIds)
    {
        if (!fragments.contains(entry))
            result.diagnostics.push_back({
                ScenarioGraphDiagnosticCode::UnknownEntryFragment, {entry},
                "Entry fragment is not declared"});
    }

    for (const auto& edge : graph.transitions)
    {
        if (!fragments.contains(edge.fromFragmentId))
        {
            result.diagnostics.push_back({
                ScenarioGraphDiagnosticCode::UnknownTransitionSource,
                {edge.fromFragmentId}, "Transition source is not declared"});
            continue;
        }
        if (!fragments.contains(edge.toFragmentId))
        {
            result.diagnostics.push_back({
                ScenarioGraphDiagnosticCode::UnknownTransitionTarget,
                {edge.fromFragmentId, edge.toFragmentId},
                "Transition target is not declared"});
            continue;
        }
        adjacency[edge.fromFragmentId].push_back(edge.toFragmentId);
    }

    for (const auto& terminal : graph.terminalFragmentIds)
    {
        if (!fragments.contains(terminal))
            result.diagnostics.push_back({
                ScenarioGraphDiagnosticCode::UnknownTerminalFragment, {terminal},
                "Terminal fragment is not declared"});
    }

    std::set<std::string> reachable;
    std::vector<std::string> pending;
    for (const auto& entry : graph.entryFragmentIds)
        if (fragments.contains(entry) && reachable.insert(entry).second)
            pending.push_back(entry);

    while (!pending.empty())
    {
        auto current = std::move(pending.back());
        pending.pop_back();
        for (const auto& next : adjacency[current])
            if (reachable.insert(next).second)
                pending.push_back(next);
    }

    for (const auto& fragment : definition.fragmentIds)
        if (!reachable.contains(fragment))
            result.diagnostics.push_back({
                ScenarioGraphDiagnosticCode::UnreachableFragment, {fragment},
                "Fragment cannot be reached from any declared entry"});

    // Tarjan strongly connected components: a component is cyclic when it
    // contains multiple nodes or a single node with a self-edge.
    std::map<std::string, int> index;
    std::map<std::string, int> lowLink;
    std::set<std::string> onStack;
    std::vector<std::string> stack;
    int nextIndex = 0;

    std::function<void(const std::string&)> visit = [&](const std::string& node)
    {
        index[node] = nextIndex;
        lowLink[node] = nextIndex++;
        stack.push_back(node);
        onStack.insert(node);

        for (const auto& next : adjacency[node])
        {
            if (!index.contains(next))
            {
                visit(next);
                lowLink[node] = std::min(lowLink[node], lowLink[next]);
            }
            else if (onStack.contains(next))
                lowLink[node] = std::min(lowLink[node], index[next]);
        }

        if (lowLink[node] != index[node])
            return;

        std::vector<std::string> component;
        while (!stack.empty())
        {
            auto member = std::move(stack.back());
            stack.pop_back();
            onStack.erase(member);
            component.push_back(member);
            if (member == node)
                break;
        }

        const bool selfLoop = component.size() == 1
            && std::find(adjacency[component.front()].begin(),
                         adjacency[component.front()].end(),
                         component.front()) != adjacency[component.front()].end();
        if (component.size() > 1 || selfLoop)
        {
            std::sort(component.begin(), component.end());
            result.diagnostics.push_back({
                ScenarioGraphDiagnosticCode::CycleDetected,
                std::move(component),
                "Declared control-flow graph contains a cycle"});
        }
    };

    for (const auto& fragment : definition.fragmentIds)
        if (!index.contains(fragment))
            visit(fragment);

    std::set<std::string> reachableTerminals;
    for (const auto& terminal : graph.terminalFragmentIds)
        if (fragments.contains(terminal) && reachable.contains(terminal))
            reachableTerminals.insert(terminal);

    if (reachableTerminals.empty())
        result.diagnostics.push_back({
            ScenarioGraphDiagnosticCode::NoReachableTerminal, {},
            "No declared terminal fragment is reachable from an entry"});

    return result;
}

std::vector<ScenarioGraphAnalysis> ScenarioGraphAnalyzer::analyzeAll(
    const ScenarioRegistry& registry) const
{
    std::vector<ScenarioGraphAnalysis> results;
    results.reserve(registry.size());
    for (const auto& [key, definition] : registry.definitions())
    {
        (void)key;
        results.push_back(analyze(definition));
    }
    return results;
}
