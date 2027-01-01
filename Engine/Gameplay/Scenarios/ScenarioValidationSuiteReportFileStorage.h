#pragma once

#include "ScenarioValidationSuiteJsonExporter.h"

#include <filesystem>
#include <string>

enum class ScenarioValidationSuiteFileStatus
{
    Success,
    InvalidPath,
    FileWriteFailed,
    InvalidDocument
};

struct ScenarioValidationSuiteFileResult
{
    ScenarioValidationSuiteFileStatus status =
        ScenarioValidationSuiteFileStatus::FileWriteFailed;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == ScenarioValidationSuiteFileStatus::Success;
    }
};

class ScenarioValidationSuiteReportFileStorage final
{
public:
    ScenarioValidationSuiteFileResult write(
        const std::filesystem::path& path,
        const ScenarioValidationSuiteReport& report) const;
};
