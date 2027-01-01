#include "ScenarioValidationRegressionAnalyzer.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <tuple>

namespace
{
using Identity = std::pair<std::string, std::uint32_t>;

int severity(ScenarioValidationStatus status)
{
    switch (status)
    {
    case ScenarioValidationStatus::Passed: return 0;
    case ScenarioValidationStatus::PartialWaiting: return 1;
    case ScenarioValidationStatus::IncompleteCoverage: return 2;
    case ScenarioValidationStatus::GraphMismatch: return 3;
    case ScenarioValidationStatus::InstructionBudgetExceeded: return 4;
    case ScenarioValidationStatus::RuntimeFailed: return 5;
    case ScenarioValidationStatus::InvalidDefinition: return 6;
    }
    return 6;
}

std::string statusName(ScenarioValidationStatus status)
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

void add(ScenarioValidationRegressionReport& report,
         ScenarioValidationRegressionKind kind,
         const Identity& id, std::string subject, std::string message)
{
    report.regressions.push_back({kind, id.first, id.second,
                                  std::move(subject), std::move(message)});
}

std::set<std::string> observedFragments(const ScenarioCoverageReport& coverage)
{
    std::set<std::string> result;
    for (const auto& fragment : coverage.fragments)
        if (fragment.observed()) result.insert(fragment.fragmentId);
    return result;
}

std::set<std::pair<std::string, std::string>> observedTransitions(
    const ScenarioCoverageReport& coverage)
{
    std::set<std::pair<std::string, std::string>> result;
    for (const auto& transition : coverage.transitions)
        if (transition.observed())
            result.emplace(transition.fromFragmentId, transition.toFragmentId);
    return result;
}

std::set<std::string> graphDiagnosticKeys(const ScenarioValidationResult& validation)
{
    std::set<std::string> result;
    for (const auto& diagnostic : validation.graphAnalysis.diagnostics)
    {
        std::string key = std::to_string(static_cast<int>(diagnostic.code));
        key += ":";
        for (const auto& id : diagnostic.fragmentIds)
            key += id + ",";
        key += diagnostic.message;
        result.insert(std::move(key));
    }
    return result;
}
}

ScenarioValidationRegressionReport ScenarioValidationRegressionAnalyzer::compare(
    const ScenarioValidationSuiteReport& baseline,
    const ScenarioValidationSuiteReport& current) const
{
    ScenarioValidationRegressionReport result;
    result.baselineScenarioCount = baseline.scenarios.size();
    result.currentScenarioCount = current.scenarios.size();

    std::map<Identity, const ScenarioValidationSuiteEntry*> before;
    std::map<Identity, const ScenarioValidationSuiteEntry*> after;
    for (const auto& entry : baseline.scenarios)
        before.emplace(Identity{entry.scenarioId, entry.version}, &entry);
    for (const auto& entry : current.scenarios)
        after.emplace(Identity{entry.scenarioId, entry.version}, &entry);

    for (const auto& item : after)
    {
        const auto& id = item.first;
        if (!before.contains(id))
            add(result, ScenarioValidationRegressionKind::ScenarioAdded, id, {},
                "Scenario is present only in the current validation report.");
    }
    for (const auto& [id, entry] : before)
        if (!after.contains(id))
            add(result, ScenarioValidationRegressionKind::ScenarioRemoved, id, {},
                "Scenario is present only in the baseline validation report.");

    for (const auto& [id, oldEntry] : before)
    {
        const auto found = after.find(id);
        if (found == after.end())
            continue;
        const auto& oldValidation = oldEntry->validation;
        const auto& newValidation = found->second->validation;
        const int oldSeverity = severity(oldValidation.status);
        const int newSeverity = severity(newValidation.status);
        if (newSeverity > oldSeverity)
            add(result, ScenarioValidationRegressionKind::StatusWorsened, id, {},
                "Validation status changed from " + statusName(oldValidation.status)
                + " to " + statusName(newValidation.status) + ".");
        else if (newSeverity < oldSeverity)
            add(result, ScenarioValidationRegressionKind::StatusImproved, id, {},
                "Validation status improved from " + statusName(oldValidation.status)
                + " to " + statusName(newValidation.status) + ".");

        const auto oldFragments = observedFragments(oldValidation.coverage);
        const auto newFragments = observedFragments(newValidation.coverage);
        for (const auto& fragment : oldFragments)
            if (!newFragments.contains(fragment))
                add(result, ScenarioValidationRegressionKind::FragmentNoLongerObserved,
                    id, fragment, "Previously observed fragment is no longer observed.");

        const auto oldTransitions = observedTransitions(oldValidation.coverage);
        const auto newTransitions = observedTransitions(newValidation.coverage);
        for (const auto& edge : oldTransitions)
            if (!newTransitions.contains(edge))
                add(result, ScenarioValidationRegressionKind::TransitionNoLongerObserved,
                    id, edge.first + "->" + edge.second,
                    "Previously observed transition is no longer observed.");

        if (newValidation.coverage.fragmentCoveragePercent
            + 1e-9 < oldValidation.coverage.fragmentCoveragePercent)
            add(result, ScenarioValidationRegressionKind::FragmentCoverageDecreased,
                id, {}, "Fragment coverage percentage decreased.");
        if (newValidation.coverage.transitionCoveragePercent
            + 1e-9 < oldValidation.coverage.transitionCoveragePercent)
            add(result, ScenarioValidationRegressionKind::TransitionCoverageDecreased,
                id, {}, "Transition coverage percentage decreased.");

        const auto oldDiagnostics = graphDiagnosticKeys(oldValidation);
        const auto newDiagnostics = graphDiagnosticKeys(newValidation);
        for (const auto& diagnostic : newDiagnostics)
            if (!oldDiagnostics.contains(diagnostic))
                add(result, ScenarioValidationRegressionKind::NewGraphDiagnostic,
                    id, diagnostic, "A new scenario graph diagnostic appeared.");
        for (const auto& diagnostic : oldDiagnostics)
            if (!newDiagnostics.contains(diagnostic))
                add(result, ScenarioValidationRegressionKind::ResolvedGraphDiagnostic,
                    id, diagnostic, "A previous scenario graph diagnostic was resolved.");
    }
    return result;
}
