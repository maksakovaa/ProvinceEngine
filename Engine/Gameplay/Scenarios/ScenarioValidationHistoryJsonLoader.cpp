#include "ScenarioValidationHistoryJsonLoader.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <set>
#include <string>

namespace
{
using Json = nlohmann::json;

bool parseKind(const std::string& value, ScenarioValidationRegressionKind& kind)
{
    static const std::pair<const char*, ScenarioValidationRegressionKind> values[] = {
        {"scenario_added", ScenarioValidationRegressionKind::ScenarioAdded},
        {"scenario_removed", ScenarioValidationRegressionKind::ScenarioRemoved},
        {"status_worsened", ScenarioValidationRegressionKind::StatusWorsened},
        {"status_improved", ScenarioValidationRegressionKind::StatusImproved},
        {"fragment_coverage_decreased", ScenarioValidationRegressionKind::FragmentCoverageDecreased},
        {"transition_coverage_decreased", ScenarioValidationRegressionKind::TransitionCoverageDecreased},
        {"fragment_no_longer_observed", ScenarioValidationRegressionKind::FragmentNoLongerObserved},
        {"transition_no_longer_observed", ScenarioValidationRegressionKind::TransitionNoLongerObserved},
        {"new_graph_diagnostic", ScenarioValidationRegressionKind::NewGraphDiagnostic},
        {"resolved_graph_diagnostic", ScenarioValidationRegressionKind::ResolvedGraphDiagnostic}
    };
    for (const auto& item : values)
        if (value == item.first) { kind = item.second; return true; }
    return false;
}

bool parseEvent(const std::string& value, ScenarioValidationHistoryEvent& event)
{
    if (value == "first_detected") event = ScenarioValidationHistoryEvent::FirstDetected;
    else if (value == "still_present") event = ScenarioValidationHistoryEvent::StillPresent;
    else if (value == "resolved") event = ScenarioValidationHistoryEvent::Resolved;
    else if (value == "reappeared") event = ScenarioValidationHistoryEvent::Reappeared;
    else return false;
    return true;
}

bool parseRegression(const Json& json, ScenarioValidationRegression& result)
{
    if (!json.is_object() || json.size() != 5
        || !json.contains("kind") || !json["kind"].is_string()
        || !json.contains("scenarioId") || !json["scenarioId"].is_string()
        || !json.contains("version") || !json["version"].is_number_unsigned()
        || !json.contains("subject") || !json["subject"].is_string()
        || !json.contains("message") || !json["message"].is_string())
        return false;
    if (!parseKind(json["kind"].get<std::string>(), result.kind))
        return false;
    result.scenarioId = json["scenarioId"].get<std::string>();
    result.version = json["version"].get<std::uint32_t>();
    result.subject = json["subject"].get<std::string>();
    result.message = json["message"].get<std::string>();
    return !result.scenarioId.empty() && result.version > 0;
}
}

ScenarioValidationHistoryLoadResult ScenarioValidationHistoryJsonLoader::load(
    std::string_view document) const
{
    ScenarioValidationHistoryLoadResult result;
    try
    {
        const auto root = Json::parse(document);
        if (!root.is_object() || !root.contains("formatVersion")
            || !root["formatVersion"].is_number_integer())
            throw std::runtime_error("Invalid history document header.");
        if (root["formatVersion"].get<int>() != 1)
        {
            result.status = ScenarioValidationHistoryLoadStatus::UnsupportedVersion;
            result.message = "Unsupported scenario validation history format version.";
            return result;
        }
        if (root.size() != 6 || !root.contains("lastRevision")
            || !root["lastRevision"].is_string()
            || !root.contains("recordCount") || !root["recordCount"].is_number_unsigned()
            || !root.contains("activeIssueCount") || !root["activeIssueCount"].is_number_unsigned()
            || !root.contains("records") || !root["records"].is_array()
            || !root.contains("updates") || !root["updates"].is_array())
            throw std::runtime_error("Invalid history document structure.");

        std::vector<ScenarioValidationHistoryRecord> records;
        std::vector<ScenarioValidationHistoryUpdate> updates;
        for (const auto& item : root["records"])
        {
            if (!item.is_object() || item.size() != 6
                || !item.contains("regression") || !item.contains("firstSeenRevision")
                || !item.contains("lastSeenRevision") || !item.contains("resolvedRevision")
                || !item.contains("recurrenceCount") || !item.contains("active")
                || !item["firstSeenRevision"].is_string()
                || !item["lastSeenRevision"].is_string()
                || !item["resolvedRevision"].is_string()
                || !item["recurrenceCount"].is_number_unsigned()
                || !item["active"].is_boolean())
                throw std::runtime_error("Invalid history record.");
            ScenarioValidationHistoryRecord record;
            if (!parseRegression(item["regression"], record.regression))
                throw std::runtime_error("Invalid history regression.");
            record.firstSeenRevision = item["firstSeenRevision"].get<std::string>();
            record.lastSeenRevision = item["lastSeenRevision"].get<std::string>();
            record.resolvedRevision = item["resolvedRevision"].get<std::string>();
            record.recurrenceCount = item["recurrenceCount"].get<std::size_t>();
            record.active = item["active"].get<bool>();
            records.push_back(std::move(record));
        }
        for (const auto& item : root["updates"])
        {
            if (!item.is_object() || item.size() != 3
                || !item.contains("revision") || !item["revision"].is_string()
                || !item.contains("event") || !item["event"].is_string()
                || !item.contains("regression"))
                throw std::runtime_error("Invalid history update.");
            ScenarioValidationHistoryUpdate update;
            update.revision = item["revision"].get<std::string>();
            if (!parseEvent(item["event"].get<std::string>(), update.event)
                || !parseRegression(item["regression"], update.regression))
                throw std::runtime_error("Invalid history update values.");
            updates.push_back(std::move(update));
        }

        ScenarioValidationHistory loaded;
        const auto lastRevision = root["lastRevision"].get<std::string>();
        if (root["recordCount"].get<std::size_t>() != records.size()
            || root["activeIssueCount"].get<std::size_t>()
                != static_cast<std::size_t>(std::count_if(records.begin(), records.end(),
                    [](const auto& item) { return item.active; }))
            || !loaded.restore(std::move(records), std::move(updates), lastRevision))
            throw std::runtime_error("History consistency validation failed.");

        result.history = std::move(loaded);
        result.status = ScenarioValidationHistoryLoadStatus::Success;
        return result;
    }
    catch (const std::exception& error)
    {
        result.status = ScenarioValidationHistoryLoadStatus::InvalidDocument;
        result.message = error.what();
        return result;
    }
}
