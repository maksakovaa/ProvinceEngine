#include "Engine/Gameplay/Scenarios/ScenarioCoverageJsonExporter.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <string>
#include <vector>

namespace
{
void require(bool condition, const char* = "")
{
    if (!condition)
        std::abort();
}

ScenarioCoverageReport makeFirst()
{
    ScenarioCoverageReport report;
    report.scenarioId = "intro";
    report.version = 2;
    report.fragments = {{"start", 3}, {"branch_a", 1}, {"branch_b", 0}};
    report.transitions = {{"start", "branch_a", 1}, {"start", "branch_b", 0}};
    report.observedFragmentCount = 2;
    report.totalFragmentCount = 3;
    report.observedTransitionCount = 1;
    report.totalTransitionCount = 2;
    report.fragmentCoveragePercent = 200.0 / 3.0;
    report.transitionCoveragePercent = 50.0;
    return report;
}

ScenarioCoverageReport makeSecond()
{
    ScenarioCoverageReport report;
    report.scenarioId = "ending";
    report.version = 1;
    report.fragments = {{"finish", 4}};
    report.observedFragmentCount = 1;
    report.totalFragmentCount = 1;
    report.fragmentCoveragePercent = 100.0;
    return report;
}

void testRoundTripMultipleReports()
{
    const std::vector<ScenarioCoverageReport> expected{makeFirst(), makeSecond()};
    const ScenarioCoverageJsonExporter exporter;
    const auto json = exporter.exportReports(expected);
    const auto parsed = nlohmann::json::parse(json);
    require(parsed["formatVersion"] == 1, "format version is present");
    require(parsed["reports"].size() == 2, "multiple scenarios share one document");
    require(parsed["reports"][0]["fragments"][2]["observed"] == false,
            "unobserved fragments are explicit");
    require(parsed["reports"][0]["transitions"][0]["executionCount"] == 1,
            "transition execution counts are exported");

    const auto restored = exporter.readReports(json);
    require(restored.succeeded() && restored.reports.size() == 2,
            "exported reports can be read back");
    require(restored.reports[0].scenarioId == "intro"
                && restored.reports[0].version == 2,
            "scenario identity and version round-trip");
    require(restored.reports[0].observedFragmentCount == 2
                && restored.reports[0].totalFragmentCount == 3,
            "fragment counts round-trip");
    require(restored.reports[0].fragmentCoveragePercent == expected[0].fragmentCoveragePercent,
            "fragment percentage round-trips");
    require(restored.reports[1].scenarioId == "ending"
                && restored.reports[1].transitionCoveragePercent == 0.0,
            "second report round-trips with no declared transitions");
}

void testMalformedJsonIsRejected()
{
    const auto result = ScenarioCoverageJsonExporter{}.readReports("{broken");
    require(result.status == ScenarioCoverageJsonStatus::InvalidJson,
            "malformed JSON has a distinct status");
    require(result.reports.empty(), "malformed document produces no partial reports");
}

void testUnsupportedVersionAndUnknownFieldsAreRejected()
{
    const auto version = ScenarioCoverageJsonExporter{}.readReports(
        R"({"formatVersion":2,"reports":[]})");
    require(version.status == ScenarioCoverageJsonStatus::InvalidDocument,
            "unsupported format version is rejected");

    const auto unknown = ScenarioCoverageJsonExporter{}.readReports(
        R"({"formatVersion":1,"reports":[],"unexpected":true})");
    require(unknown.status == ScenarioCoverageJsonStatus::InvalidDocument,
            "unknown root fields are rejected");
}

void testInconsistentDerivedCountsAreRejected()
{
    auto json = nlohmann::json::parse(
        ScenarioCoverageJsonExporter{}.exportReports({makeFirst()}));
    json["reports"][0]["observedFragmentCount"] = 3;
    const auto result = ScenarioCoverageJsonExporter{}.readReports(json.dump());
    require(result.status == ScenarioCoverageJsonStatus::InvalidDocument,
            "inconsistent aggregate counts are rejected");
}

void testDuplicateScenarioAndFragmentIdsAreRejected()
{
    auto json = nlohmann::json::parse(
        ScenarioCoverageJsonExporter{}.exportReports({makeFirst(), makeSecond()}));
    json["reports"][1]["scenarioId"] = "intro";
    json["reports"][1]["version"] = 2;
    const auto duplicateScenario = ScenarioCoverageJsonExporter{}.readReports(json.dump());
    require(duplicateScenario.status == ScenarioCoverageJsonStatus::InvalidDocument,
            "duplicate scenario version is rejected");

    json = nlohmann::json::parse(
        ScenarioCoverageJsonExporter{}.exportReports({makeFirst()}));
    json["reports"][0]["fragments"][1]["id"] = "start";
    const auto duplicateFragment = ScenarioCoverageJsonExporter{}.readReports(json.dump());
    require(duplicateFragment.status == ScenarioCoverageJsonStatus::InvalidDocument,
            "duplicate fragment id is rejected");
}

void testObservedFlagsMustMatchExecutionCounts()
{
    auto json = nlohmann::json::parse(
        ScenarioCoverageJsonExporter{}.exportReports({makeFirst()}));
    json["reports"][0]["fragments"][0]["observed"] = false;
    const auto result = ScenarioCoverageJsonExporter{}.readReports(json.dump());
    require(result.status == ScenarioCoverageJsonStatus::InvalidDocument,
            "observed flags must agree with execution counts");
}
}

int main()
{
    testRoundTripMultipleReports();
    testMalformedJsonIsRejected();
    testUnsupportedVersionAndUnknownFieldsAreRejected();
    testInconsistentDerivedCountsAreRejected();
    testDuplicateScenarioAndFragmentIdsAreRejected();
    testObservedFlagsMustMatchExecutionCounts();
}
