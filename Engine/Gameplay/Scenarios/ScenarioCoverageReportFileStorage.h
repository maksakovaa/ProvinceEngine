#pragma once

#include "ScenarioCoverageJsonExporter.h"

#include <filesystem>
#include <string>
#include <vector>

enum class ScenarioCoverageFileStatus
{
    Success,
    InvalidPath,
    FileReadFailed,
    FileWriteFailed,
    InvalidJson,
    InvalidDocument
};

struct ScenarioCoverageFileResult
{
    ScenarioCoverageFileStatus status = ScenarioCoverageFileStatus::FileReadFailed;
    std::vector<ScenarioCoverageReport> reports;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == ScenarioCoverageFileStatus::Success;
    }
};

// Stores diagnostic coverage reports separately from game-save data.
class ScenarioCoverageReportFileStorage final
{
public:
    ScenarioCoverageFileResult write(
        const std::filesystem::path& path,
        const std::vector<ScenarioCoverageReport>& reports) const;

    ScenarioCoverageFileResult read(
        const std::filesystem::path& path) const;
};
