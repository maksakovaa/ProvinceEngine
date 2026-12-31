#pragma once

#include "ScenarioWaitResolver.h"
#include "../../Core/GameState/GameState.h"

#include <string>

enum class ScenarioResumeStatus
{
    Resumed,
    InvalidRequest,
    InstanceNotFound,
    AmbiguousInstance,
    StaleRequest,
    InvalidExecutionState
};

struct ScenarioResumeResult
{
    ScenarioResumeStatus status = ScenarioResumeStatus::InvalidRequest;
    std::string instanceId;
    std::string resumePointId;
    ScenarioResumeReason reason = ScenarioResumeReason::Event;
    // Choice option ID or event ID; empty for a game-time wait.
    std::string payload;

    bool succeeded() const noexcept
    {
        return status == ScenarioResumeStatus::Resumed;
    }
};

// Applies a previously resolved resume request to persistent scenario state.
// It does not execute script code or manage coroutine scheduling.
class ScenarioRuntime final
{
public:
    ScenarioResumeResult resume(
        GameState& state,
        const ScenarioResumeRequest& request) const;
};
