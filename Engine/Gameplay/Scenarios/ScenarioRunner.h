#pragma once

#include "ScenarioRegistry.h"
#include "ScenarioExecutionTrace.h"
#include "../../Core/GameState/GameState.h"

#include <cstddef>
#include <exception>
#include <string>
#include <string_view>

enum class ScenarioRunStatus
{
    Waiting,
    Completed,
    InstructionBudgetExhausted,
    InvalidInstance,
    InvalidExecutionState,
    MissingScenario,
    MissingFragmentFactory,
    InvalidInstruction,
    InvalidInstructionReference,
    Failed
};

struct ScenarioRunResult
{
    ScenarioRunStatus status = ScenarioRunStatus::InvalidInstance;
    std::string instanceId;
    std::size_t instructionsProcessed = 0;
    std::exception_ptr exception;
    ScenarioExecutionTrace trace;

    bool succeeded() const noexcept
    {
        return status == ScenarioRunStatus::Waiting
            || status == ScenarioRunStatus::Completed
            || status == ScenarioRunStatus::InstructionBudgetExhausted;
    }
};

// Executes one instruction boundary at a time. Each registered fragment
// factory must be restartable from the frame's fragment ID and yield at most
// one instruction. The temporary coroutine is destroyed before persistent
// state changes; continuation IDs select the next factory after a load.
class ScenarioRunner final
{
public:
    explicit ScenarioRunner(const ScenarioRegistry& registry) noexcept
        : m_registry(registry)
    {
    }

    ScenarioRunResult run(
        GameState& state,
        std::string_view instanceId,
        std::size_t instructionBudget) const;

private:
    const ScenarioRegistry& m_registry;
};
