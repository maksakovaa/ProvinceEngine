#pragma once

#include "ScenarioValidationHistoryJsonExporter.h"
#include "ScenarioValidationHistoryJsonLoader.h"

#include <filesystem>
#include <string>

enum class ScenarioValidationHistoryFileStatus
{
    Success,
    InvalidPath,
    FileReadFailed,
    FileWriteFailed,
    UnsupportedVersion,
    InvalidDocument
};

struct ScenarioValidationHistoryFileResult
{
    ScenarioValidationHistoryFileStatus status =
        ScenarioValidationHistoryFileStatus::FileWriteFailed;
    std::string message;
    bool succeeded() const noexcept
    {
        return status == ScenarioValidationHistoryFileStatus::Success;
    }
};

class ScenarioValidationHistoryFileStorage final
{
public:
    ScenarioValidationHistoryFileResult write(
        const std::filesystem::path& path,
        const ScenarioValidationHistory& history) const;
    ScenarioValidationHistoryFileResult read(
        const std::filesystem::path& path,
        ScenarioValidationHistory& output) const;
};
