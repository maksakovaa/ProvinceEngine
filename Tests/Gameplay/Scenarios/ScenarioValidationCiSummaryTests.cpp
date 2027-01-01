#include "Engine/Gameplay/Scenarios/ScenarioValidationCiSummary.h"
#include "Engine/Gameplay/Scenarios/ScenarioValidationCiSummaryFileStorage.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <filesystem>
#include <iostream>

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

ScenarioValidationRegressionReport comparison(bool issue)
{
    ScenarioValidationRegressionReport result;
    if (issue)
        result.regressions.push_back({
            ScenarioValidationRegressionKind::StatusWorsened,
            "intro", 1, "status", "Scenario status worsened."});
    return result;
}

ScenarioValidationSuiteReport suite(
    ScenarioValidationStatus status = ScenarioValidationStatus::Passed)
{
    ScenarioValidationSuiteReport result;
    ScenarioValidationResult validation;
    validation.status = status;
    result.scenarios.push_back({"intro", 1, validation});
    switch (status)
    {
    case ScenarioValidationStatus::Passed: result.passedCount = 1; break;
    case ScenarioValidationStatus::PartialWaiting: result.partialWaitingCount = 1; break;
    case ScenarioValidationStatus::InvalidDefinition: result.invalidDefinitionCount = 1; break;
    case ScenarioValidationStatus::GraphMismatch: result.graphMismatchCount = 1; break;
    case ScenarioValidationStatus::InstructionBudgetExceeded:
        result.instructionBudgetExceededCount = 1; break;
    case ScenarioValidationStatus::RuntimeFailed: result.runtimeFailedCount = 1; break;
    case ScenarioValidationStatus::IncompleteCoverage: result.incompleteCoverageCount = 1; break;
    }
    return result;
}

void testNewAndReappearedRegressionsFail()
{
    ScenarioValidationHistory history;
    require(history.record("rev-1", comparison(true)), "new issue recorded");
    auto result = ScenarioValidationCiSummaryAnalyzer{}.analyze(history, suite());
    require(result.status == ScenarioValidationCiStatus::Failed
                && result.newRegressions.size() == 1
                && result.activeRegressions.size() == 1,
            "new regression fails CI and appears in active list");

    require(history.record("rev-2", comparison(false)), "issue resolved");
    require(history.record("rev-3", comparison(true)), "issue reappeared");
    result = ScenarioValidationCiSummaryAnalyzer{}.analyze(history, suite());
    require(result.status == ScenarioValidationCiStatus::Failed
                && result.reappearedRegressions.size() == 1,
            "reappeared regression fails CI");
}

void testPersistentAndResolvedRegressions()
{
    ScenarioValidationHistory history;
    require(history.record("rev-1", comparison(true)), "initial issue recorded");
    require(history.record("rev-2", comparison(true)), "persistent issue recorded");
    auto result = ScenarioValidationCiSummaryAnalyzer{}.analyze(history, suite());
    require(result.status == ScenarioValidationCiStatus::Warnings
                && result.activeRegressions.size() == 1
                && result.newRegressions.empty(),
            "existing issue warns but does not fail CI");

    require(history.record("rev-3", comparison(false)), "issue resolved");
    result = ScenarioValidationCiSummaryAnalyzer{}.analyze(history, suite());
    require(result.status == ScenarioValidationCiStatus::Passed
                && result.resolvedRegressions.size() == 1
                && result.activeRegressions.empty(),
            "resolved issue permits passed status");
}

void testValidationStatusPolicy()
{
    ScenarioValidationHistory history;
    require(history.record("rev-1", comparison(false)), "clean revision recorded");

    auto result = ScenarioValidationCiSummaryAnalyzer{}.analyze(
        history, suite(ScenarioValidationStatus::PartialWaiting));
    require(result.status == ScenarioValidationCiStatus::Warnings,
            "partial waiting is a warning");

    result = ScenarioValidationCiSummaryAnalyzer{}.analyze(
        history, suite(ScenarioValidationStatus::RuntimeFailed));
    require(result.status == ScenarioValidationCiStatus::Failed,
            "runtime failure fails CI");

    ScenarioValidationSuiteReport emptySuite;
    result = ScenarioValidationCiSummaryAnalyzer{}.analyze(history, emptySuite);
    require(result.status == ScenarioValidationCiStatus::Failed,
            "empty validation suite cannot pass CI");
}

void testJsonExport()
{
    ScenarioValidationHistory history;
    require(history.record("build-42", comparison(true)), "issue recorded");
    const auto summary = ScenarioValidationCiSummaryAnalyzer{}.analyze(history, suite());
    const auto json = nlohmann::json::parse(
        ScenarioValidationCiSummaryJsonExporter{}.exportSummary(summary));
    require(json["formatVersion"] == 1
                && json["revision"] == "build-42"
                && json["status"] == "failed"
                && json["regressions"]["new"].size() == 1
                && json["regressions"]["active"].size() == 1,
            "JSON export includes status and regression categories");

    const auto path = std::filesystem::temp_directory_path()
        / "province-scenario-validation-ci-summary.json";
    const auto written = ScenarioValidationCiSummaryFileStorage{}.write(path, summary);
    require(written.succeeded(), "CI summary file written");
    std::filesystem::remove(path);
}
}

int main()
{
    testNewAndReappearedRegressionsFail();
    testPersistentAndResolvedRegressions();
    testValidationStatusPolicy();
    testJsonExport();
    std::cout << "All ScenarioValidationCiSummary tests passed.\n";
    return 0;
}
