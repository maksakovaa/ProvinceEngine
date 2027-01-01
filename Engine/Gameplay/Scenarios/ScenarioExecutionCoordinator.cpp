#include "ScenarioExecutionCoordinator.h"

#include <algorithm>
#include <cstddef>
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
    const std::size_t freshlyResolvedCount = ready.size();
    for (const auto& deferred : input.deferredResumeRequests)
    {
        // Only a fresh signal for the same instance supersedes a deferred
        // request. Multiple deferred requests for one instance are meaningful
        // (for example, one continue signal per line in a text sequence) and
        // must retain their order.
        const auto superseded = std::find_if(
            ready.begin(),
            ready.begin() + static_cast<std::ptrdiff_t>(freshlyResolvedCount),
            [&](const ScenarioResumeRequest& request)
            {
                return request.instanceId == deferred.instanceId;
            });
        if (superseded == ready.begin()
            + static_cast<std::ptrdiff_t>(freshlyResolvedCount))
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
