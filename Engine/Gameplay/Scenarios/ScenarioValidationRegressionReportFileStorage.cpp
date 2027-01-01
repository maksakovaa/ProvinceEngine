#include "ScenarioValidationRegressionReportFileStorage.h"

#include "Engine/Persistence/SaveFileStorage.h"

#include <exception>

ScenarioValidationRegressionFileResult
ScenarioValidationRegressionReportFileStorage::write(
    const std::filesystem::path& path,
    const ScenarioValidationRegressionReport& report) const
{
    if (path.empty() || path.filename().empty())
        return {ScenarioValidationRegressionFileStatus::InvalidPath,
                "A non-empty regression report path is required."};

    std::string document;
    try
    {
        document = ScenarioValidationRegressionJsonExporter{}.exportReport(report);
    }
    catch (const std::exception& error)
    {
        return {ScenarioValidationRegressionFileStatus::InvalidDocument, error.what()};
    }

    const auto result = SaveFileStorage{}.write(path, document);
    if (!result.succeeded())
    {
        const std::string message = result.errors().empty()
            ? "The regression report could not be written."
            : result.errors().front().message;
        return {ScenarioValidationRegressionFileStatus::FileWriteFailed, message};
    }
    return {ScenarioValidationRegressionFileStatus::Success, {}};
}
