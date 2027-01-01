#pragma once

#include "ScenarioValidationRunner.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct ScenarioValidationSuiteEntry
{
    std::string scenarioId;
    std::uint32_t version = 0;
    ScenarioValidationResult validation;
};

struct ScenarioValidationSuiteReport
{
    std::vector<ScenarioValidationSuiteEntry> scenarios;
    std::size_t passedCount = 0;
    std::size_t partialWaitingCount = 0;
    std::size_t invalidDefinitionCount = 0;
    std::size_t graphMismatchCount = 0;
    std::size_t instructionBudgetExceededCount = 0;
    std::size_t runtimeFailedCount = 0;
    std::size_t incompleteCoverageCount = 0;

    bool allPassed() const noexcept
    {
        return !scenarios.empty() && passedCount == scenarios.size();
    }
};
