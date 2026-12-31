#pragma once

#include "ScenarioExecutionCoordinator.h"
#include "ScenarioGraphAnalyzer.h"
#include "ScenarioTraceAnalyzer.h"

#include <cstddef>
#include <string>
#include <vector>

enum class ScenarioValidationStatus
{
    Passed,
    PartialWaiting,
    InvalidDefinition,
    GraphMismatch,
    InstructionBudgetExceeded,
    RuntimeFailed
};

struct ScenarioValidationEntryResult
{
    std::string entryFragmentId;
    ScenarioRunStatus runStatus = ScenarioRunStatus::InvalidInstance;
    std::size_t instructionsProcessed = 0;
    ScenarioExecutionTrace trace;
};

struct ScenarioValidationOptions
{
    std::size_t instructionBudgetPerEntry = 256;
};

struct ScenarioValidationResult
{
    ScenarioValidationStatus status = ScenarioValidationStatus::InvalidDefinition;
    ScenarioGraphAnalysis graphAnalysis;
    ScenarioTraceComparison traceComparison;
    std::vector<ScenarioValidationEntryResult> entries;
    ScenarioExecutionTrace trace;

    bool succeeded() const noexcept
    {
        return status == ScenarioValidationStatus::Passed;
    }
};

// Runs every declared entry fragment in an isolated copy of the supplied
// GameState. Execution stops at the first external wait in each entry; the
// partial trace makes the reached wait and continuation visible to the caller.
class ScenarioValidationRunner final
{
public:
    ScenarioValidationResult validate(
        const ScenarioDefinition& definition,
        const ScenarioRegistry& registry,
        const GameState& initialState = {},
        ScenarioValidationOptions options = {}) const;
};
