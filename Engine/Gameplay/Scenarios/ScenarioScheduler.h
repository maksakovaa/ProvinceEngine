#pragma once

#include "ScenarioRuntime.h"

#include <cstddef>
#include <vector>

// Bounded, deterministic dispatch of requests produced by ScenarioWaitResolver.
// Deferred requests are returned to the caller; this class owns no hidden queue
// and does not execute script instructions or advance game time.
struct ScenarioScheduleResult
{
    std::vector<ScenarioResumeResult> processed;
    std::vector<ScenarioResumeRequest> deferred;
};

class ScenarioScheduler final
{
public:
    explicit ScenarioScheduler(ScenarioRuntime runtime = {}) noexcept
        : m_runtime(runtime)
    {
    }

    // The budget counts dispatched requests, including requests rejected as
    // stale/invalid. The caller retains and resubmits deferred requests.
    ScenarioScheduleResult processReady(
        GameState& state,
        const std::vector<ScenarioResumeRequest>& ready,
        std::size_t dispatchBudget) const;

private:
    ScenarioRuntime m_runtime;
};
