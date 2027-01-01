#pragma once

#include "ScenarioValidationHistory.h"

#include <string>
#include <string_view>

enum class ScenarioValidationHistoryLoadStatus
{
    Success,
    InvalidDocument,
    UnsupportedVersion
};

struct ScenarioValidationHistoryLoadResult
{
    ScenarioValidationHistoryLoadStatus status =
        ScenarioValidationHistoryLoadStatus::InvalidDocument;
    ScenarioValidationHistory history;
    std::string message;
    bool succeeded() const noexcept
    {
        return status == ScenarioValidationHistoryLoadStatus::Success;
    }
};

class ScenarioValidationHistoryJsonLoader final
{
public:
    ScenarioValidationHistoryLoadResult load(std::string_view document) const;
};
