#include "ScenarioGraphPathGenerator.h"

#include <algorithm>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
using Adjacency = std::map<std::string, std::vector<ScenarioTransition>>;

bool validDefinition(const ScenarioDefinition& definition)
{
    if (definition.scenarioId.empty() || definition.version == 0
        || !definition.graph || definition.graph->entryFragmentIds.empty())
        return false;

    std::set<std::string> fragments;
    for (const auto& fragment : definition.fragmentIds)
        if (fragment.empty() || !fragments.insert(fragment).second)
            return false;
    if (fragments.empty())
        return false;

    std::set<std::string> entries;
    for (const auto& entry : definition.graph->entryFragmentIds)
        if (!fragments.contains(entry) || !entries.insert(entry).second)
            return false;

    std::set<std::string> terminals;
    for (const auto& terminal : definition.graph->terminalFragmentIds)
        if (!fragments.contains(terminal) || !terminals.insert(terminal).second)
            return false;

    std::set<std::pair<std::string, std::string>> edges;
    for (const auto& edge : definition.graph->transitions)
        if (!fragments.contains(edge.fromFragmentId)
            || !fragments.contains(edge.toFragmentId)
            || !edges.emplace(edge.fromFragmentId, edge.toFragmentId).second)
            return false;
    return true;
}

std::vector<ScenarioTransition> shortestPath(
    const Adjacency& adjacency,
    const std::string& start,
    const std::string& target)
{
    if (start == target)
        return {};

    std::queue<std::string> pending;
    std::map<std::string, ScenarioTransition> predecessor;
    std::set<std::string> visited{start};
    pending.push(start);

    while (!pending.empty())
    {
        const auto current = pending.front();
        pending.pop();
        const auto found = adjacency.find(current);
        if (found == adjacency.end())
            continue;

        for (const auto& edge : found->second)
        {
            if (!visited.insert(edge.toFragmentId).second)
                continue;
            predecessor.emplace(edge.toFragmentId, edge);
            if (edge.toFragmentId == target)
            {
                std::vector<ScenarioTransition> path;
                std::string node = target;
                while (node != start)
                {
                    const auto step = predecessor.find(node);
                    if (step == predecessor.end())
                        return {};
                    path.push_back(step->second);
                    node = step->second.fromFragmentId;
                }
                std::reverse(path.begin(), path.end());
                return path;
            }
            pending.push(edge.toFragmentId);
        }
    }
    return {};
}

void appendPathVariants(
    ScenarioGraphPathGenerationResult& result,
    const std::string& entry,
    const std::string& suffix,
    const std::vector<ScenarioTransition>& transitions,
    const std::vector<ScenarioTransitionSignal>& bindings,
    std::size_t maxPaths)
{
    std::vector<ScenarioWaitResolutionInput> selectedSignals;
    std::size_t variantIndex = 0;

    const auto build = [&](const auto& self, std::size_t edgeIndex) -> void
    {
        if (result.paths.size() >= maxPaths)
        {
            result.truncated = true;
            return;
        }
        if (edgeIndex == transitions.size())
        {
            ScenarioValidationPath path;
            path.pathId = "auto/" + entry + "/" + suffix
                + "/variant/" + std::to_string(variantIndex++);
            path.entryFragmentId = entry;
            path.resumeSignals = selectedSignals;
            result.paths.push_back(std::move(path));
            return;
        }

        const auto& edge = transitions[edgeIndex];
        bool hasBinding = false;
        for (const auto& binding : bindings)
        {
            if (binding.fromFragmentId != edge.fromFragmentId
                || binding.toFragmentId != edge.toFragmentId)
                continue;

            hasBinding = true;
            selectedSignals.push_back(binding.signal);
            self(self, edgeIndex + 1);
            selectedSignals.pop_back();
            if (result.truncated)
                return;
        }

        if (!hasBinding)
            self(self, edgeIndex + 1);
    };

    build(build, 0);
}
}

ScenarioGraphPathGenerationResult ScenarioGraphPathGenerator::generate(
    const ScenarioDefinition& definition,
    const std::vector<ScenarioTransitionSignal>& signals,
    std::size_t maxPaths) const
{
    ScenarioGraphPathGenerationResult result;
    if (!validDefinition(definition) || maxPaths == 0)
        return result;

    std::set<std::pair<std::string, std::string>> declaredEdges;
    for (const auto& edge : definition.graph->transitions)
        declaredEdges.emplace(edge.fromFragmentId, edge.toFragmentId);

    for (const auto& binding : signals)
    {
        const auto edge = std::make_pair(binding.fromFragmentId, binding.toFragmentId);
        if (!declaredEdges.contains(edge))
            return result;
    }

    Adjacency adjacency;
    for (const auto& edge : definition.graph->transitions)
        adjacency[edge.fromFragmentId].push_back(edge);

    const auto appendPath = [&](const std::string& entry,
                                const std::string& suffix,
                                const std::vector<ScenarioTransition>& transitions)
    {
        appendPathVariants(
            result, entry, suffix, transitions, signals, maxPaths);
    };

    for (std::size_t entryIndex = 0;
         entryIndex < definition.graph->entryFragmentIds.size(); ++entryIndex)
    {
        const auto& entry = definition.graph->entryFragmentIds[entryIndex];
        const std::string entrySuffix = std::to_string(entryIndex);

        for (std::size_t edgeIndex = 0;
             edgeIndex < definition.graph->transitions.size(); ++edgeIndex)
        {
            const auto& targetEdge = definition.graph->transitions[edgeIndex];
            auto prefix = shortestPath(adjacency, entry, targetEdge.fromFragmentId);
            if (entry != targetEdge.fromFragmentId && prefix.empty())
                continue;

            prefix.push_back(targetEdge);
            for (std::size_t terminalIndex = 0;
                 terminalIndex < definition.graph->terminalFragmentIds.size();
                 ++terminalIndex)
            {
                const auto& terminal = definition.graph->terminalFragmentIds[terminalIndex];
                auto suffix = shortestPath(
                    adjacency, targetEdge.toFragmentId, terminal);
                if (targetEdge.toFragmentId != terminal && suffix.empty())
                    continue;

                auto completePath = prefix;
                completePath.insert(
                    completePath.end(), suffix.begin(), suffix.end());
                appendPath(
                    entry,
                    entrySuffix + "/edge/" + std::to_string(edgeIndex)
                        + "/terminal/" + std::to_string(terminalIndex),
                    completePath);
                if (result.truncated)
                    break;
            }
            if (result.truncated)
                break;
        }
        if (result.truncated)
            break;

        if (std::find(
                definition.graph->terminalFragmentIds.begin(),
                definition.graph->terminalFragmentIds.end(),
                entry) != definition.graph->terminalFragmentIds.end())
        {
            appendPath(entry, entrySuffix + "/terminal/self", {});
        }
        if (result.truncated)
            break;
    }

    for (const auto& terminal : definition.graph->terminalFragmentIds)
    {
        const bool reachable = std::any_of(
            definition.graph->entryFragmentIds.begin(),
            definition.graph->entryFragmentIds.end(),
            [&](const std::string& entry)
            {
                return entry == terminal
                    || !shortestPath(adjacency, entry, terminal).empty();
            });
        if (!reachable)
            result.unreachableTerminalFragmentIds.push_back(terminal);
    }

    for (const auto& edge : definition.graph->transitions)
    {
        bool reachable = false;
        for (const auto& entry : definition.graph->entryFragmentIds)
        {
            if (entry == edge.fromFragmentId
                || !shortestPath(adjacency, entry, edge.fromFragmentId).empty())
            {
                reachable = true;
                break;
            }
        }
        if (!reachable)
            result.unreachableTransitions.push_back(edge);
    }

    std::sort(result.unreachableTerminalFragmentIds.begin(),
              result.unreachableTerminalFragmentIds.end());
    result.unreachableTerminalFragmentIds.erase(
        std::unique(result.unreachableTerminalFragmentIds.begin(),
                    result.unreachableTerminalFragmentIds.end()),
        result.unreachableTerminalFragmentIds.end());

    result.status = ScenarioGraphPathGenerationStatus::Generated;
    return result;
}
