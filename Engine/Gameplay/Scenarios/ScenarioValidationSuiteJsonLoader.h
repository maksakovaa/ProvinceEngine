#pragma once

#include "ScenarioValidationSuiteReport.h"

#include <string>
#include <string_view>

enum class ScenarioValidationSuiteLoadStatus
{
    Success,
    InvalidDocument,
    UnsupportedVersion
};

struct ScenarioValidationSuiteLoadResult
{
    ScenarioValidationSuiteLoadStatus status =
        ScenarioValidationSuiteLoadStatus::InvalidDocument;
    ScenarioValidationSuiteReport report;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == ScenarioValidationSuiteLoadStatus::Success;
    }
};

class ScenarioValidationSuiteJsonLoader final
{
public:
    ScenarioValidationSuiteLoadResult load(std::string_view document) const;
};
