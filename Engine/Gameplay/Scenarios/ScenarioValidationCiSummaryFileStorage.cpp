#include "ScenarioValidationCiSummaryFileStorage.h"

#include "Engine/Persistence/SaveFileStorage.h"

#include <exception>

ScenarioValidationCiSummaryFileResult ScenarioValidationCiSummaryFileStorage::write(
    const std::filesystem::path& path,
    const ScenarioValidationCiSummary& summary) const
{
    if (path.empty() || path.filename().empty())
        return {ScenarioValidationCiSummaryFileStatus::InvalidPath,
                "A non-empty CI summary path is required."};
    if (summary.revision.empty() || summary.scenarioCount == 0
        || summary.passedCount + summary.partialWaitingCount
            + summary.failedScenarioCount != summary.scenarioCount
        || summary.activeIssueCount != summary.activeRegressions.size())
        return {ScenarioValidationCiSummaryFileStatus::InvalidSummary,
                "The CI summary is incomplete or internally inconsistent."};

    try
    {
        const auto document =
            ScenarioValidationCiSummaryJsonExporter{}.exportSummary(summary);
        const auto result = SaveFileStorage{}.write(path, document);
        if (!result.succeeded())
            return {ScenarioValidationCiSummaryFileStatus::FileWriteFailed,
                    result.errors().empty() ? "CI summary write failed."
                                            : result.errors().front().message};
        return {ScenarioValidationCiSummaryFileStatus::Success, {}};
    }
    catch (const std::exception& error)
    {
        return {ScenarioValidationCiSummaryFileStatus::InvalidSummary, error.what()};
    }
}
