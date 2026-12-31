#pragma once

#include "ScenarioValidationRunner.h"

#include <cstddef>
#include <string>
#include <vector>

struct ScenarioTransitionSignal
{
    std::string fromFragmentId;
    std::string toFragmentId;
    ScenarioWaitResolutionInput signal;
};

enum class ScenarioGraphPathGenerationStatus
{
    Generated,
    InvalidDefinition
};

struct ScenarioGraphPathGenerationResult
{
    ScenarioGraphPathGenerationStatus status =
        ScenarioGraphPathGenerationStatus::InvalidDefinition;
    std::vector<ScenarioValidationPath> paths;
    std::vector<ScenarioTransition> unreachableTransitions;
    std::vector<std::string> unreachableTerminalFragmentIds;
    bool truncated = false;

    bool succeeded() const noexcept
    {
        return status == ScenarioGraphPathGenerationStatus::Generated;
    }
};

// Builds deterministic shortest test paths from each entry to every declared
// transition and terminal. Externally gated transitions are supplied with
// event/choice/time signal batches; ordinary Continue edges need no binding.
class ScenarioGraphPathGenerator final
{
public:
    ScenarioGraphPathGenerationResult generate(
        const ScenarioDefinition& definition,
        const std::vector<ScenarioTransitionSignal>& signals = {},
        std::size_t maxPaths = 256) const;
};
