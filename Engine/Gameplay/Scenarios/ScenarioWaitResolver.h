#pragma once

#include "ScenarioWaitState.h"
#include "../../Core/GameState/GameState.h"

#include <string>
#include <vector>

struct ScenarioChoiceSelection
{
    std::string instanceId;
    std::string choiceSetId;
    std::string optionId;
};

// A request for the runtime to resume an instance. Resolving readiness does
// not consume the wait state or modify the instance.
struct ScenarioResumeRequest
{
    std::string instanceId;
    std::string resumePointId;
    ScenarioResumeReason reason = ScenarioResumeReason::Event;
    std::string payload;
};

struct ScenarioWaitResolutionInput
{
    std::vector<ScenarioChoiceSelection> choices;
    std::vector<std::string> continueInstanceIds;
    std::vector<std::string> events;
};

class ScenarioWaitResolver final
{
public:
    // Results follow the order of GameState::scenarios.instances.
    // Time waits use the absolute minute derived from the supplied game state.
    std::vector<ScenarioResumeRequest> resolve(
        const GameState& state,
        const ScenarioWaitResolutionInput& input = {}) const;
};
