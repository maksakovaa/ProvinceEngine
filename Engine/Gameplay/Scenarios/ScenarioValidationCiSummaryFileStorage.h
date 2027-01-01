#pragma once

#include "ScenarioValidationCiSummaryJsonExporter.h"

#include <filesystem>
#include <string>

enum class ScenarioValidationCiSummaryFileStatus
{
    Success,
    InvalidPath,
    InvalidSummary,
    FileWriteFailed
};

struct ScenarioValidationCiSummaryFileResult
{
    ScenarioValidationCiSummaryFileStatus status =
        ScenarioValidationCiSummaryFileStatus::FileWriteFailed;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == ScenarioValidationCiSummaryFileStatus::Success;
    }
};

class ScenarioValidationCiSummaryFileStorage final
{
public:
    ScenarioValidationCiSummaryFileResult write(
        const std::filesystem::path& path,
        const ScenarioValidationCiSummary& summary) const;
};
