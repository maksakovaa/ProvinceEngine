#include "ScenarioExecutionCoordinator.h"

#include <algorithm>
#include <utility>

ScenarioExecutionResult ScenarioExecutionCoordinator::process(
    GameState& state,
    const ScenarioExecutionInput& input,
    std::size_t dispatchBudget,
    std::size_t instructionBudget) const
{
    ScenarioExecutionResult result;

    // Freshly resolved signals take precedence over previously deferred
    // requests for the same instance, preventing an old request from masking
    // a newer wait state.
    auto ready = m_resolver.resolve(state, input.signals);
    for (const auto& deferred : input.deferredResumeRequests)
    {
        const auto duplicate = std::find_if(
            ready.begin(), ready.end(),
            [&](const ScenarioResumeRequest& request)
            {
                return request.instanceId == deferred.instanceId;
            });
        if (duplicate == ready.end())
            ready.push_back(deferred);
    }

    result.scheduling = m_scheduler.processReady(state, ready, dispatchBudget);

    std::vector<std::string> runnable;
    runnable.reserve(input.runnableInstanceIds.size()
        + result.scheduling.processed.size());

    const auto appendUnique = [&](const std::string& id)
    {
        if (id.empty())
            return;
        if (std::find(runnable.begin(), runnable.end(), id) == runnable.end())
            runnable.push_back(id);
    };

    for (const auto& id : input.runnableInstanceIds)
        appendUnique(id);

    for (const auto& resumed : result.scheduling.processed)
    {
        if (resumed.status == ScenarioResumeStatus::Resumed)
            appendUnique(resumed.instanceId);
    }

    std::size_t remainingInstructions = instructionBudget;
    for (const auto& id : runnable)
    {
        if (remainingInstructions == 0)
        {
            result.deferredRunnableInstanceIds.push_back(id);
            continue;
        }

        auto run = m_runner.run(state, id, remainingInstructions);
        result.instructionsProcessed += run.instructionsProcessed;
        remainingInstructions -= run.instructionsProcessed;
        result.trace.insert(result.trace.end(), run.trace.begin(), run.trace.end());

        if (run.status == ScenarioRunStatus::InstructionBudgetExhausted)
            result.deferredRunnableInstanceIds.push_back(id);

        result.runs.push_back(std::move(run));
    }

    return result;
}
