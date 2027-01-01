#pragma once

#include <cstdint>
#include <string>
#include <vector>

enum class ScenarioTraceEventKind
{
    Continue,
    WaitForChoice,
    WaitForContinue,
    WaitForGameTime,
    WaitForEvent,
    Call,
    Return,
    Complete,
    CoroutineCompleted
};

struct ScenarioTraceEvent
{
    ScenarioTraceEventKind kind = ScenarioTraceEventKind::Continue;
    std::string instanceId;
    std::string sourceScenarioId;
    std::uint32_t sourceVersion = 0;
    std::string sourceFragmentId;
    std::string targetScenarioId;
    std::uint32_t targetVersion = 0;
    std::string targetFragmentId;
    std::string signalId;
};

using ScenarioExecutionTrace = std::vector<ScenarioTraceEvent>;
