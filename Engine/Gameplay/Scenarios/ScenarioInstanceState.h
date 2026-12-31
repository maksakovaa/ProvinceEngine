#pragma once

#include "ScriptExecutionStack.h"
#include "ScenarioWaitState.h"
#include "VariableStore.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Persistent data for one active scenario invocation.
struct ScenarioInstanceState
{
    std::string instanceId;
    std::string scenarioId;
    std::uint32_t scenarioVersion = 1;
    VariableStore variables;
    ScriptExecutionStack execution;
    ScenarioWaitState waitState;
    std::optional<ScenarioResumeInput> pendingResumeInput;
};

// Persistent script globals and active scenario instances.
// Runtime coroutine objects are intentionally not part of this structure.
struct ScenarioRuntimeState
{
    VariableStore globalVariables;
    std::vector<ScenarioInstanceState> instances;
};
