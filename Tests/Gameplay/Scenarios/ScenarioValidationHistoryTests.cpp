#include "Engine/Gameplay/Scenarios/ScenarioValidationHistory.h"
#include "Engine/Gameplay/Scenarios/ScenarioValidationHistoryJsonExporter.h"
#include "Engine/Gameplay/Scenarios/ScenarioValidationHistoryJsonLoader.h"
#include "Engine/Gameplay/Scenarios/ScenarioValidationHistoryFileStorage.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

ScenarioValidationRegressionReport report(bool issue)
{
    ScenarioValidationRegressionReport result;
    if (issue)
        result.regressions.push_back({
            ScenarioValidationRegressionKind::StatusWorsened,
            "intro", 1, "", "Scenario status worsened."});
    return result;
}

void testIssueLifecycle()
{
    ScenarioValidationHistory history;
    require(history.record("build-100", report(true)), "first history record accepted");
    require(history.activeIssueCount() == 1 && history.records().size() == 1,
            "new regression becomes active");
    require(history.updates().back().event == ScenarioValidationHistoryEvent::FirstDetected,
            "first detection event emitted");

    require(history.record("build-101", report(true)), "second history record accepted");
    require(history.records().front().recurrenceCount == 1
                && history.updates().back().event == ScenarioValidationHistoryEvent::StillPresent,
            "persistent issue retains its original lifecycle");

    require(history.record("build-102", report(false)), "resolution record accepted");
    require(history.activeIssueCount() == 0
                && history.records().front().resolvedRevision == "build-102",
            "disappearing regression is marked resolved");

    require(history.record("build-103", report(true)), "reappearance record accepted");
    require(history.activeIssueCount() == 1
                && history.records().front().recurrenceCount == 2
                && history.updates().back().event == ScenarioValidationHistoryEvent::Reappeared,
            "resolved issue is recognized when it returns");

    const auto json = nlohmann::json::parse(
        ScenarioValidationHistoryJsonExporter{}.exportHistory(history));
    require(json["formatVersion"] == 1
                && json["activeIssueCount"] == 1
                && json["records"].size() == 1
                && json["updates"].size() == 4
                && json["updates"].back()["event"] == "reappeared",
            "history JSON preserves issue lifecycle and recurrence");

    const auto loaded = ScenarioValidationHistoryJsonLoader{}.load(json.dump());
    require(loaded.succeeded()
                && loaded.history.activeIssueCount() == 1
                && loaded.history.records().front().recurrenceCount == 2
                && loaded.history.lastRevision() == "build-103",
            "history JSON roundtrip restores lifecycle state");
    const auto malformed = ScenarioValidationHistoryJsonLoader{}.load(
        R"({"formatVersion":1,"records":[]})");
    require(!malformed.succeeded(), "malformed history JSON rejected");
}

void testFileStorageRoundtrip()
{
    ScenarioValidationHistory history;
    require(history.record("build-a", report(true)), "storage fixture history created");
    const auto path = std::filesystem::temp_directory_path()
        / "province-scenario-validation-history-test.json";
    const auto written = ScenarioValidationHistoryFileStorage{}.write(path, history);
    require(written.succeeded(), "history file written");

    ScenarioValidationHistory loaded;
    const auto read = ScenarioValidationHistoryFileStorage{}.read(path, loaded);
    require(read.succeeded() && loaded.activeIssueCount() == 1
                && loaded.lastRevision() == "build-a",
            "history file loaded");
    std::filesystem::remove(path);
}

void testRevisionWithoutIssuesRoundtrip()
{
    ScenarioValidationHistory history;
    require(history.record("clean-build", report(false)),
            "clean revision accepted");
    const auto json = nlohmann::json::parse(
        ScenarioValidationHistoryJsonExporter{}.exportHistory(history));
    const auto loaded = ScenarioValidationHistoryJsonLoader{}.load(json.dump());
    require(loaded.succeeded() && loaded.history.lastRevision() == "clean-build"
                && loaded.history.updates().empty(),
            "revision without lifecycle events survives roundtrip");
}

void testRejectsInvalidRevision()
{
    ScenarioValidationHistory history;
    require(!history.record("", report(true)), "empty revision rejected");
    require(history.record("build-1", report(true)), "valid revision accepted");
    require(!history.record("build-1", report(false)), "duplicate revision rejected");
    require(history.activeIssueCount() == 1, "duplicate revision leaves history unchanged");
}
}

int main()
{
    testIssueLifecycle();
    testRejectsInvalidRevision();
    testRevisionWithoutIssuesRoundtrip();
    testFileStorageRoundtrip();
    std::cout << "All ScenarioValidationHistory tests passed.\n";
    return 0;
}
