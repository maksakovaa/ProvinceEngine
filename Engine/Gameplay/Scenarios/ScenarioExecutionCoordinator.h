#pragma once

#include "ScenarioRunner.h"
#include "ScenarioExecutionTrace.h"
#include "ScenarioScheduler.h"
#include "ScenarioWaitResolver.h"

#include <cstddef>
#include <string>
#include <vector>

// Input carried by the application between execution cycles. Deferred resume
// requests and runnable instances remain caller-owned and must be resubmitted.
struct ScenarioExecutionInput
{
    ScenarioWaitResolutionInput signals;
    std::vector<ScenarioResumeRequest> deferredResumeRequests;
    // New instances and previously deferred runnable instances to execute.
    std::vector<std::string> runnableInstanceIds;
};

struct ScenarioExecutionResult
{
    ScenarioScheduleResult scheduling;
    std::vector<ScenarioRunResult> runs;
    std::vector<std::string> deferredRunnableInstanceIds;
    std::size_t instructionsProcessed = 0;
    ScenarioExecutionTrace trace;
};

// Joins wait resolution, bounded resume dispatch and bounded script execution.
// It does not own queues, advance game time, or depend on the presentation layer.
class ScenarioExecutionCoordinator final
{
public:
    explicit ScenarioExecutionCoordinator(const ScenarioRegistry& registry) noexcept
        : m_runner(registry)
    {
    }

    ScenarioExecutionResult process(
        GameState& state,
        const ScenarioExecutionInput& input,
        std::size_t dispatchBudget,
        std::size_t instructionBudget) const;

private:
    ScenarioWaitResolver m_resolver;
    ScenarioScheduler m_scheduler;
    ScenarioRunner m_runner;
};
