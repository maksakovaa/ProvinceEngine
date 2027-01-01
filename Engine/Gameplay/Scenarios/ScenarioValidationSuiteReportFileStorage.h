#pragma once

#include "ScenarioValidationSuiteJsonExporter.h"
#include "ScenarioValidationSuiteJsonLoader.h"

#include <filesystem>
#include <string>

enum class ScenarioValidationSuiteFileStatus
{
    Success,
    InvalidPath,
    FileWriteFailed,
    FileReadFailed,
    UnsupportedVersion,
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
    ScenarioValidationSuiteFileResult read(
        const std::filesystem::path& path,
        ScenarioValidationSuiteReport& output) const;
};
