#pragma once

#include "ScenarioValidationRegressionJsonExporter.h"

#include <filesystem>
#include <string>

enum class ScenarioValidationRegressionFileStatus
{
    Success,
    InvalidPath,
    FileWriteFailed,
    InvalidDocument
};

struct ScenarioValidationRegressionFileResult
{
    ScenarioValidationRegressionFileStatus status =
        ScenarioValidationRegressionFileStatus::FileWriteFailed;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == ScenarioValidationRegressionFileStatus::Success;
    }
};

class ScenarioValidationRegressionReportFileStorage final
{
public:
    ScenarioValidationRegressionFileResult write(
        const std::filesystem::path& path,
        const ScenarioValidationRegressionReport& report) const;
};
