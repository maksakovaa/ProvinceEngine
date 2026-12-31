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
    // Signals are applied in order, one execution cycle per item, only while
    // the entry is suspended. Unused signals are ignored.
    std::vector<ScenarioWaitResolutionInput> resumeSignals;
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
// GameState. Optional external signals can resume waits deterministically.
// The original GameState is never modified.
class ScenarioValidationRunner final
{
public:
    ScenarioValidationResult validate(
        const ScenarioDefinition& definition,
        const ScenarioRegistry& registry,
        const GameState& initialState = {},
        ScenarioValidationOptions options = {}) const;
};
