#pragma once

#include "ScenarioValidationSuiteReport.h"

#include <algorithm>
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

    bool hasRegressions() const noexcept
    {
        return std::any_of(regressions.begin(), regressions.end(), [](const auto& item) {
            switch (item.kind)
            {
            case ScenarioValidationRegressionKind::ScenarioRemoved:
            case ScenarioValidationRegressionKind::StatusWorsened:
            case ScenarioValidationRegressionKind::FragmentCoverageDecreased:
            case ScenarioValidationRegressionKind::TransitionCoverageDecreased:
            case ScenarioValidationRegressionKind::FragmentNoLongerObserved:
            case ScenarioValidationRegressionKind::TransitionNoLongerObserved:
            case ScenarioValidationRegressionKind::NewGraphDiagnostic:
                return true;
            case ScenarioValidationRegressionKind::ScenarioAdded:
            case ScenarioValidationRegressionKind::StatusImproved:
            case ScenarioValidationRegressionKind::ResolvedGraphDiagnostic:
                return false;
            }
            return false;
        });
    }
};

class ScenarioValidationRegressionAnalyzer final
{
public:
    ScenarioValidationRegressionReport compare(
        const ScenarioValidationSuiteReport& baseline,
        const ScenarioValidationSuiteReport& current) const;
};
