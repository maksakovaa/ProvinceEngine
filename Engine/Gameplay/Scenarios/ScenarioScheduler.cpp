#include "ScenarioScheduler.h"

#include <algorithm>

ScenarioScheduleResult ScenarioScheduler::processReady(
    GameState& state,
    const std::vector<ScenarioResumeRequest>& ready,
    std::size_t dispatchBudget) const
{
    ScenarioScheduleResult result;
    const std::size_t processedCount = std::min(dispatchBudget, ready.size());

    result.processed.reserve(processedCount);
    result.deferred.reserve(ready.size() - processedCount);

    for (std::size_t i = 0; i < processedCount; ++i)
        result.processed.push_back(m_runtime.resume(state, ready[i]));

    result.deferred.insert(
        result.deferred.end(),
        ready.begin() + static_cast<std::ptrdiff_t>(processedCount),
        ready.end());

    return result;
}
