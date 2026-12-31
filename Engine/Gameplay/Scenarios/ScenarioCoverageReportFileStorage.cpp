#include "ScenarioCoverageReportFileStorage.h"

#include "Engine/Persistence/SaveFileStorage.h"

#include <exception>
#include <utility>

namespace
{
bool isValidPath(const std::filesystem::path& path)
{
    return !path.empty() && !path.filename().empty();
}

ScenarioCoverageFileResult failure(
    ScenarioCoverageFileStatus status,
    std::string message)
{
    ScenarioCoverageFileResult result;
    result.status = status;
    result.message = std::move(message);
    return result;
}

std::string firstStorageError(const SaveOperationResult& result)
{
    if (result.errors().empty())
        return "The file operation failed.";
    return result.errors().front().message;
}
}

ScenarioCoverageFileResult ScenarioCoverageReportFileStorage::write(
    const std::filesystem::path& path,
    const std::vector<ScenarioCoverageReport>& reports) const
{
    if (!isValidPath(path))
    {
        return failure(
            ScenarioCoverageFileStatus::InvalidPath,
            "A non-empty report file path is required.");
    }

    std::string document;
    try
    {
        document = ScenarioCoverageJsonExporter{}.exportReports(reports);
    }
    catch (const std::exception& error)
    {
        return failure(
            ScenarioCoverageFileStatus::InvalidDocument,
            error.what());
    }

    const auto storageResult = SaveFileStorage{}.write(path, document);
    if (!storageResult.succeeded())
    {
        return failure(
            ScenarioCoverageFileStatus::FileWriteFailed,
            firstStorageError(storageResult));
    }

    ScenarioCoverageFileResult result;
    result.status = ScenarioCoverageFileStatus::Success;
    return result;
}

ScenarioCoverageFileResult ScenarioCoverageReportFileStorage::read(
    const std::filesystem::path& path) const
{
    if (!isValidPath(path))
    {
        return failure(
            ScenarioCoverageFileStatus::InvalidPath,
            "A non-empty report file path is required.");
    }

    std::string document;
    const auto storageResult = SaveFileStorage{}.read(path, document);
    if (!storageResult.succeeded())
    {
        return failure(
            ScenarioCoverageFileStatus::FileReadFailed,
            firstStorageError(storageResult));
    }

    const auto parsed = ScenarioCoverageJsonExporter{}.readReports(document);
    if (!parsed.succeeded())
    {
        const auto status = parsed.status == ScenarioCoverageJsonStatus::InvalidJson
            ? ScenarioCoverageFileStatus::InvalidJson
            : ScenarioCoverageFileStatus::InvalidDocument;
        return failure(status, parsed.message);
    }

    ScenarioCoverageFileResult result;
    result.status = ScenarioCoverageFileStatus::Success;
    result.reports = parsed.reports;
    return result;
}
