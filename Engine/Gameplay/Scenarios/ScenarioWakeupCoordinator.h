#pragma once

#include "ScenarioScheduler.h"
#include "ScenarioWaitResolver.h"

#include <cstddef>

// Coordinates external game signals with scenario wait resolution.
// It owns neither a queue nor game time; deferred requests remain caller-owned.
struct ScenarioWakeupResult
{
    std::size_t readyCount = 0;
    ScenarioScheduleResult schedule;
};

class ScenarioWakeupCoordinator final
{
public:
    ScenarioWakeupCoordinator(
        ScenarioWaitResolver resolver = {},
        ScenarioScheduler scheduler = ScenarioScheduler{}) noexcept
        : m_resolver(resolver)
        , m_scheduler(scheduler)
    {
    }

    // Call after applying a player choice, publishing game events, or advancing
    // game time. Time waits are evaluated against the current GameState.
    // The caller must retain and resubmit schedule.deferred.
    ScenarioWakeupResult dispatch(
        GameState& state,
        const ScenarioWaitResolutionInput& input,
        std::size_t dispatchBudget) const;

private:
    ScenarioWaitResolver m_resolver;
    ScenarioScheduler m_scheduler;
};
