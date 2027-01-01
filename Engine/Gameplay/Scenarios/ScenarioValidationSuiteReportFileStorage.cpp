#include "ScenarioValidationSuiteReportFileStorage.h"

#include "Engine/Persistence/SaveFileStorage.h"

#include <exception>
#include <utility>

ScenarioValidationSuiteFileResult
ScenarioValidationSuiteReportFileStorage::write(
    const std::filesystem::path& path,
    const ScenarioValidationSuiteReport& report) const
{
    if (path.empty() || path.filename().empty())
        return {ScenarioValidationSuiteFileStatus::InvalidPath,
                "A non-empty validation report path is required."};

    std::string document;
    try
    {
        document = ScenarioValidationSuiteJsonExporter{}.exportReport(report);
    }
    catch (const std::exception& error)
    {
        return {ScenarioValidationSuiteFileStatus::InvalidDocument, error.what()};
    }

    const auto result = SaveFileStorage{}.write(path, document);
    if (!result.succeeded())
    {
        const std::string message = result.errors().empty()
            ? "The validation report could not be written."
            : result.errors().front().message;
        return {ScenarioValidationSuiteFileStatus::FileWriteFailed, message};
    }
    return {ScenarioValidationSuiteFileStatus::Success, {}};
}

ScenarioValidationSuiteFileResult
ScenarioValidationSuiteReportFileStorage::read(
    const std::filesystem::path& path,
    ScenarioValidationSuiteReport& output) const
{
    if (path.empty() || path.filename().empty())
        return {ScenarioValidationSuiteFileStatus::InvalidPath,
                "A non-empty validation report path is required."};

    std::string document;
    const auto readResult = SaveFileStorage{}.read(path, document);
    if (!readResult.succeeded())
    {
        const std::string message = readResult.errors().empty()
            ? "The validation report could not be read."
            : readResult.errors().front().message;
        return {ScenarioValidationSuiteFileStatus::FileReadFailed, message};
    }

    const auto loaded = ScenarioValidationSuiteJsonLoader{}.load(document);
    if (!loaded.succeeded())
    {
        const auto status = loaded.status
                == ScenarioValidationSuiteLoadStatus::UnsupportedVersion
            ? ScenarioValidationSuiteFileStatus::UnsupportedVersion
            : ScenarioValidationSuiteFileStatus::InvalidDocument;
        return {status, loaded.message};
    }

    output = loaded.report;
    return {ScenarioValidationSuiteFileStatus::Success, {}};
}
