#include "ScenarioValidationHistoryFileStorage.h"

#include "Engine/Persistence/SaveFileStorage.h"

#include <exception>
#include <utility>

ScenarioValidationHistoryFileResult ScenarioValidationHistoryFileStorage::write(
    const std::filesystem::path& path,
    const ScenarioValidationHistory& history) const
{
    if (path.empty() || path.filename().empty())
        return {ScenarioValidationHistoryFileStatus::InvalidPath,
                "A non-empty history path is required."};
    try
    {
        const auto document = ScenarioValidationHistoryJsonExporter{}.exportHistory(history);
        const auto result = SaveFileStorage{}.write(path, document);
        if (!result.succeeded())
            return {ScenarioValidationHistoryFileStatus::FileWriteFailed,
                    result.errors().empty() ? "History write failed."
                                            : result.errors().front().message};
        return {ScenarioValidationHistoryFileStatus::Success, {}};
    }
    catch (const std::exception& error)
    {
        return {ScenarioValidationHistoryFileStatus::InvalidDocument, error.what()};
    }
}

ScenarioValidationHistoryFileResult ScenarioValidationHistoryFileStorage::read(
    const std::filesystem::path& path,
    ScenarioValidationHistory& output) const
{
    if (path.empty() || path.filename().empty())
        return {ScenarioValidationHistoryFileStatus::InvalidPath,
                "A non-empty history path is required."};
    std::string document;
    const auto read = SaveFileStorage{}.read(path, document);
    if (!read.succeeded())
        return {ScenarioValidationHistoryFileStatus::FileReadFailed,
                read.errors().empty() ? "History read failed."
                                      : read.errors().front().message};

    const auto loaded = ScenarioValidationHistoryJsonLoader{}.load(document);
    if (!loaded.succeeded())
        return {loaded.status == ScenarioValidationHistoryLoadStatus::UnsupportedVersion
                    ? ScenarioValidationHistoryFileStatus::UnsupportedVersion
                    : ScenarioValidationHistoryFileStatus::InvalidDocument,
                loaded.message};
    output = loaded.history;
    return {ScenarioValidationHistoryFileStatus::Success, {}};
}
