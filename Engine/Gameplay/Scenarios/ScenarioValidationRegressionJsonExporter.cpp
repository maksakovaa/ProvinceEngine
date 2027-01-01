#include "ScenarioValidationRegressionJsonExporter.h"

#include <nlohmann/json.hpp>

namespace
{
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
}

std::string ScenarioValidationRegressionJsonExporter::exportReport(
    const ScenarioValidationRegressionReport& report) const
{
    nlohmann::json root{
        {"formatVersion", 1},
        {"baselineScenarioCount", report.baselineScenarioCount},
        {"currentScenarioCount", report.currentScenarioCount},
        {"regressionCount", report.regressions.size()},
        {"hasRegressions", report.hasRegressions()},
        {"regressions", nlohmann::json::array()}
    };
    for (const auto& item : report.regressions)
        root["regressions"].push_back({
            {"kind", kindName(item.kind)},
            {"scenarioId", item.scenarioId},
            {"version", item.version},
            {"subject", item.subject},
            {"message", item.message}
        });
    return root.dump(2);
}
