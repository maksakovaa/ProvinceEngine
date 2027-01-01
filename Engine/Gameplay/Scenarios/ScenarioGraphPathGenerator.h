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

// Builds deterministic test paths from each entry through every declared edge
// to each reachable terminal. This keeps generated validation runs complete
// instead of intentionally stopping at intermediate wait states. Externally
// gated transitions are supplied with event/choice/continue/time signal batches.
class ScenarioGraphPathGenerator final
{
public:
    ScenarioGraphPathGenerationResult generate(
        const ScenarioDefinition& definition,
        const std::vector<ScenarioTransitionSignal>& signals = {},
        std::size_t maxPaths = 256) const;
};
