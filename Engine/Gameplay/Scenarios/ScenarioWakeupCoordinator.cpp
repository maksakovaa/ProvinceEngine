#include "ScenarioWakeupCoordinator.h"

ScenarioWakeupResult ScenarioWakeupCoordinator::dispatch(
    GameState& state,
    const ScenarioWaitResolutionInput& input,
    std::size_t dispatchBudget) const
{
    const auto ready = m_resolver.resolve(state, input);

    ScenarioWakeupResult result;
    result.readyCount = ready.size();
    result.schedule = m_scheduler.processReady(state, ready, dispatchBudget);
    return result;
}
