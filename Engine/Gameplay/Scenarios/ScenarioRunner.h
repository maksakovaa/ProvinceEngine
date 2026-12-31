#pragma once

#include "ScenarioRegistry.h"
#include "../../Core/GameState/GameState.h"

#include <cstddef>
#include <exception>
#include <string>
#include <string_view>

enum class ScenarioRunStatus
{
    Advanced,
    Waiting,
    Completed,
    InstructionBudgetExhausted,
    InvalidInstance,
    InvalidExecutionState,
    MissingScenario,
    MissingFragmentFactory,
    InvalidInstruction,
    Failed
};

struct ScenarioRunResult
{
    ScenarioRunStatus status = ScenarioRunStatus::InvalidInstance;
    std::string instanceId;
    std::size_t instructionsProcessed = 0;
    std::exception_ptr exception;

    bool succeeded() const noexcept
    {
        return status == ScenarioRunStatus::Advanced
            || status == ScenarioRunStatus::Waiting
            || status == ScenarioRunStatus::Completed
            || status == ScenarioRunStatus::InstructionBudgetExhausted;
    }
};

// Executes one instruction boundary at a time. Coroutine frames are created
// for a single step and destroyed before persistent state is mutated. The
// saved ScriptFrame fragment ID is therefore the restart point after a load.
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
