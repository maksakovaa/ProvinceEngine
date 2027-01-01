#pragma once

#include "ScenarioWaitResolver.h"
#include "ScriptExecutionContext.h"
#include "../../Core/GameState/GameState.h"

#include <optional>
#include <string>
#include <string_view>

enum class ScenarioResumeStatus
{
    Resumed,
    AdvancedTextLine,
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

    // Reads or consumes the input produced by the most recent successful resume.
    // Duplicate or unknown instance IDs are treated as not found.
    std::optional<ScenarioResumeInput> pendingResumeInput(
        const GameState& state,
        std::string_view instanceId) const;

    std::optional<ScenarioResumeInput> consumeResumeInput(
        GameState& state,
        std::string_view instanceId) const;

    // The returned context references GameState storage. Discard it before
    // loading/swapping GameState or structurally modifying scenario instances
    // or the current execution stack.
    std::optional<ScriptExecutionContext> executionContext(
        GameState& state,
        std::string_view instanceId) const;
};
