#include "ScenarioValidationHistoryJsonExporter.h"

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

const char* eventName(ScenarioValidationHistoryEvent event)
{
    switch (event)
    {
    case ScenarioValidationHistoryEvent::FirstDetected: return "first_detected";
    case ScenarioValidationHistoryEvent::StillPresent: return "still_present";
    case ScenarioValidationHistoryEvent::Resolved: return "resolved";
    case ScenarioValidationHistoryEvent::Reappeared: return "reappeared";
    }
    return "first_detected";
}

nlohmann::json regressionJson(const ScenarioValidationRegression& item)
{
    return {
        {"kind", kindName(item.kind)},
        {"scenarioId", item.scenarioId},
        {"version", item.version},
        {"subject", item.subject},
        {"message", item.message}
    };
}
}

std::string ScenarioValidationHistoryJsonExporter::exportHistory(
    const ScenarioValidationHistory& history) const
{
    nlohmann::json root{
        {"formatVersion", 1},
        {"activeIssueCount", history.activeIssueCount()},
        {"recordCount", history.records().size()},
        {"lastRevision", history.lastRevision()},
        {"records", nlohmann::json::array()},
        {"updates", nlohmann::json::array()}
    };

    for (const auto& record : history.records())
    {
        root["records"].push_back({
            {"regression", regressionJson(record.regression)},
            {"firstSeenRevision", record.firstSeenRevision},
            {"lastSeenRevision", record.lastSeenRevision},
            {"resolvedRevision", record.resolvedRevision},
            {"recurrenceCount", record.recurrenceCount},
            {"active", record.active}
        });
    }
    for (const auto& update : history.updates())
    {
        root["updates"].push_back({
            {"revision", update.revision},
            {"event", eventName(update.event)},
            {"regression", regressionJson(update.regression)}
        });
    }
    return root.dump(2);
}
