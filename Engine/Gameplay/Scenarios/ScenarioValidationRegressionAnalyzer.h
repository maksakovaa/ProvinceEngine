#pragma once

#include "ScenarioValidationSuiteReport.h"

#include <string>
#include <vector>

enum class ScenarioValidationRegressionKind
{
    ScenarioAdded,
    ScenarioRemoved,
    StatusWorsened,
    StatusImproved,
    FragmentCoverageDecreased,
    TransitionCoverageDecreased,
    FragmentNoLongerObserved,
    TransitionNoLongerObserved,
    NewGraphDiagnostic,
    ResolvedGraphDiagnostic
};

struct ScenarioValidationRegression
{
    ScenarioValidationRegressionKind kind =
        ScenarioValidationRegressionKind::StatusWorsened;
    std::string scenarioId;
    std::uint32_t version = 0;
    std::string subject;
    std::string message;
};

struct ScenarioValidationRegressionReport
{
    std::vector<ScenarioValidationRegression> regressions;
    std::size_t baselineScenarioCount = 0;
    std::size_t currentScenarioCount = 0;

    bool hasRegressions() const noexcept { return !regressions.empty(); }
};

class ScenarioValidationRegressionAnalyzer final
{
public:
    ScenarioValidationRegressionReport compare(
        const ScenarioValidationSuiteReport& baseline,
        const ScenarioValidationSuiteReport& current) const;
};
