#pragma once

#include "ScenarioValidationRegressionAnalyzer.h"
#include "ScenarioValidationHistory.h"

#include <cstddef>
#include <string>
#include <vector>

enum class ScenarioValidationCiStatus
{
    Passed,
    Warnings,
    Failed
};

struct ScenarioValidationCiSummary
{
    std::string revision;
    ScenarioValidationCiStatus status = ScenarioValidationCiStatus::Failed;
    std::size_t scenarioCount = 0;
    std::size_t passedCount = 0;
    std::size_t partialWaitingCount = 0;
    std::size_t failedScenarioCount = 0;
    std::size_t activeIssueCount = 0;
    std::vector<ScenarioValidationRegression> newRegressions;
    std::vector<ScenarioValidationRegression> activeRegressions;
    std::vector<ScenarioValidationRegression> resolvedRegressions;
    std::vector<ScenarioValidationRegression> reappearedRegressions;

    bool succeeded() const noexcept
    {
        return !revision.empty() && status != ScenarioValidationCiStatus::Failed;
    }
};

class ScenarioValidationCiSummaryAnalyzer final
{
public:
    ScenarioValidationCiSummary analyze(
        const ScenarioValidationHistory& history,
        const ScenarioValidationSuiteReport& current) const;
};
