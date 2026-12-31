#pragma once

#include "ScenarioCoverageAnalyzer.h"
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
    RuntimeFailed,
    IncompleteCoverage
};

struct ScenarioValidationPath
{
    std::string pathId;
    // Signals are applied in order, one execution cycle per item, only while
    // an entry is suspended. Empty choice instanceId means the current
    // validation instance. Unused signals are ignored.
    std::vector<ScenarioWaitResolutionInput> resumeSignals;
    // Empty means this path is applied to every declared entry.
    std::string entryFragmentId;
};

struct ScenarioValidationEntryResult
{
    std::string pathId;
    std::string entryFragmentId;
    ScenarioRunStatus runStatus = ScenarioRunStatus::InvalidInstance;
    std::size_t instructionsProcessed = 0;
    ScenarioExecutionTrace trace;
};

struct ScenarioValidationOptions
{
    std::size_t instructionBudgetPerEntry = 256;
    // Legacy single-path signal sequence, used when paths is empty.
    std::vector<ScenarioWaitResolutionInput> resumeSignals;
    // Each path is run independently against every declared graph entry.
    std::vector<ScenarioValidationPath> paths;
    // When enabled, missing fragments, transitions, or terminal fragments
    // make the overall validation result IncompleteCoverage.
    bool requireCompleteCoverage = false;
};

struct ScenarioValidationResult
{
    ScenarioValidationStatus status = ScenarioValidationStatus::InvalidDefinition;
    ScenarioGraphAnalysis graphAnalysis;
    ScenarioTraceComparison traceComparison;
    ScenarioCoverageReport coverage;
    std::vector<std::string> observedTerminalFragmentIds;
    std::vector<std::string> missingTerminalFragmentIds;
    std::vector<ScenarioValidationEntryResult> entries;
    ScenarioExecutionTrace trace;

    bool coverageComplete() const noexcept
    {
        return missingTerminalFragmentIds.empty()
            && coverage.observedFragmentCount == coverage.totalFragmentCount
            && coverage.observedTransitionCount == coverage.totalTransitionCount;
    }

    bool succeeded() const noexcept
    {
        return status == ScenarioValidationStatus::Passed;
    }
};

// Runs every declared entry for each supplied test path in isolated copies
// of the GameState. The original GameState is never modified.
class ScenarioValidationRunner final
{
public:
    ScenarioValidationResult validate(
        const ScenarioDefinition& definition,
        const ScenarioRegistry& registry,
        const GameState& initialState = {},
        ScenarioValidationOptions options = {}) const;
};
