#include "ScenarioValidationCiSummary.h"

ScenarioValidationCiSummary ScenarioValidationCiSummaryAnalyzer::analyze(
    const ScenarioValidationHistory& history,
    const ScenarioValidationSuiteReport& current) const
{
    ScenarioValidationCiSummary result;
    result.revision = history.lastRevision();
    result.scenarioCount = current.scenarios.size();
    result.passedCount = current.passedCount;
    result.partialWaitingCount = current.partialWaitingCount;
    result.failedScenarioCount = current.invalidDefinitionCount
        + current.graphMismatchCount
        + current.instructionBudgetExceededCount
        + current.runtimeFailedCount
        + current.incompleteCoverageCount;
    result.activeIssueCount = history.activeIssueCount();

    for (const auto& record : history.records())
        if (record.active)
            result.activeRegressions.push_back(record.regression);

    for (const auto& update : history.updates())
    {
        if (update.revision != result.revision)
            continue;
        switch (update.event)
        {
        case ScenarioValidationHistoryEvent::FirstDetected:
            result.newRegressions.push_back(update.regression);
            break;
        case ScenarioValidationHistoryEvent::Resolved:
            result.resolvedRegressions.push_back(update.regression);
            break;
        case ScenarioValidationHistoryEvent::Reappeared:
            result.reappearedRegressions.push_back(update.regression);
            break;
        case ScenarioValidationHistoryEvent::StillPresent:
            break;
        }
    }

    const auto classifiedScenarioCount = result.passedCount
        + result.partialWaitingCount + result.failedScenarioCount;
    const bool validationFailed = result.scenarioCount == 0
        || result.failedScenarioCount != 0
        || classifiedScenarioCount != result.scenarioCount;
    const bool newRegression = !result.newRegressions.empty()
        || !result.reappearedRegressions.empty();

    if (validationFailed || newRegression)
        result.status = ScenarioValidationCiStatus::Failed;
    else if (result.activeIssueCount != 0 || result.partialWaitingCount != 0)
        result.status = ScenarioValidationCiStatus::Warnings;
    else
        result.status = ScenarioValidationCiStatus::Passed;

    return result;
}
