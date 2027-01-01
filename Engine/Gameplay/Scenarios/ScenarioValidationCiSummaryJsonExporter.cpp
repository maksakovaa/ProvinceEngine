#include "ScenarioValidationCiSummaryJsonExporter.h"

#include <nlohmann/json.hpp>

namespace
{
const char* statusName(ScenarioValidationCiStatus status)
{
    switch (status)
    {
    case ScenarioValidationCiStatus::Passed: return "passed";
    case ScenarioValidationCiStatus::Warnings: return "warnings";
    case ScenarioValidationCiStatus::Failed: return "failed";
    }
    return "failed";
}

const char* kindName(ScenarioValidationRegressionKind kind)
{
    switch (kind)
    {
    case ScenarioValidationRegressionKind::ScenarioAdded: return "scenario_added";
    case ScenarioValidationRegressionKind::ScenarioRemoved: return "scenario_removed";
    case ScenarioValidationRegressionKind::StatusWorsened: return "status_worsened";
    case ScenarioValidationRegressionKind::StatusImproved: return "status_improved";
    case ScenarioValidationRegressionKind::FragmentCoverageDecreased: return "fragment_coverage_decreased";
    case ScenarioValidationRegressionKind::TransitionCoverageDecreased: return "transition_coverage_decreased";
    case ScenarioValidationRegressionKind::FragmentNoLongerObserved: return "fragment_no_longer_observed";
    case ScenarioValidationRegressionKind::TransitionNoLongerObserved: return "transition_no_longer_observed";
    case ScenarioValidationRegressionKind::NewGraphDiagnostic: return "new_graph_diagnostic";
    case ScenarioValidationRegressionKind::ResolvedGraphDiagnostic: return "resolved_graph_diagnostic";
    }
    return "status_worsened";
}

nlohmann::json regressionsJson(
    const std::vector<ScenarioValidationRegression>& regressions)
{
    auto result = nlohmann::json::array();
    for (const auto& item : regressions)
    {
        result.push_back({
            {"kind", kindName(item.kind)},
            {"scenarioId", item.scenarioId},
            {"version", item.version},
            {"subject", item.subject},
            {"message", item.message}
        });
    }
    return result;
}
}

std::string ScenarioValidationCiSummaryJsonExporter::exportSummary(
    const ScenarioValidationCiSummary& summary) const
{
    nlohmann::json root{
        {"formatVersion", 1},
        {"revision", summary.revision},
        {"status", statusName(summary.status)},
        {"summary", {
            {"scenarioCount", summary.scenarioCount},
            {"passedCount", summary.passedCount},
            {"partialWaitingCount", summary.partialWaitingCount},
            {"failedScenarioCount", summary.failedScenarioCount},
            {"activeIssueCount", summary.activeIssueCount}
        }},
        {"regressions", {
            {"new", regressionsJson(summary.newRegressions)},
            {"active", regressionsJson(summary.activeRegressions)},
            {"resolved", regressionsJson(summary.resolvedRegressions)},
            {"reappeared", regressionsJson(summary.reappearedRegressions)}
        }}
    };
    return root.dump(2);
}
