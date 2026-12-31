#pragma once

#include "ScenarioCoverageAnalyzer.h"

#include <string>
#include <string_view>
#include <vector>

enum class ScenarioCoverageJsonStatus
{
    Success,
    InvalidJson,
    InvalidDocument
};

struct ScenarioCoverageJsonResult
{
    ScenarioCoverageJsonStatus status = ScenarioCoverageJsonStatus::InvalidDocument;
    std::vector<ScenarioCoverageReport> reports;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == ScenarioCoverageJsonStatus::Success;
    }
};

class ScenarioCoverageJsonExporter final
{
public:
    // Produces a standalone diagnostic document; it is not a save-game section.
    std::string exportReports(
        const std::vector<ScenarioCoverageReport>& reports) const;

    // Reads the exported report format, validating its schema and derived counts.
    ScenarioCoverageJsonResult readReports(std::string_view document) const;
};
