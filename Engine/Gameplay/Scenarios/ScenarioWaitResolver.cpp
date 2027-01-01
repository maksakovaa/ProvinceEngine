#include "ScenarioWaitResolver.h"

#include <algorithm>
#include <cstdint>

std::vector<ScenarioResumeRequest> ScenarioWaitResolver::resolve(
    const GameState& state,
    const ScenarioWaitResolutionInput& input) const
{
    std::vector<ScenarioResumeRequest> ready;

    const bool validTime = state.time.dayNumber >= 1
        && state.time.minuteOfDay >= 0
        && state.time.minuteOfDay < 24 * 60;

    std::int64_t currentGameMinute = 0;
    if (validTime)
    {
        currentGameMinute =
            (static_cast<std::int64_t>(state.time.dayNumber) - 1) * 24 * 60
            + state.time.minuteOfDay;
    }

    for (const auto& instance : state.scenarios.instances)
    {
        if (const auto* choice = std::get_if<PlayerChoiceWait>(&instance.waitState))
        {
            const auto selection = std::find_if(
                input.choices.begin(),
                input.choices.end(),
                [&](const ScenarioChoiceSelection& candidate)
                {
                    return candidate.instanceId == instance.instanceId
                        && candidate.choiceSetId == choice->choiceSetId
                        && !candidate.optionId.empty();
                });

            if (selection != input.choices.end())
            {
                ready.push_back({
                    instance.instanceId,
                    choice->resumePointId,
                    ScenarioResumeReason::PlayerChoice,
                    selection->optionId
                });
            }
        }
        else if (const auto* dialogue = std::get_if<ContinueWait>(&instance.waitState))
        {
            const auto continueCount = static_cast<std::size_t>(std::count(
                input.continueInstanceIds.begin(),
                input.continueInstanceIds.end(),
                instance.instanceId));
            for (std::size_t i = 0; i < continueCount; ++i)
            {
                ready.push_back({
                    instance.instanceId,
                    dialogue->resumePointId,
                    ScenarioResumeReason::PlayerContinue,
                    {}
                });
            }
        }
        else if (const auto* time = std::get_if<GameTimeWait>(&instance.waitState))
        {
            if (validTime && currentGameMinute >= time->targetGameMinute)
            {
                ready.push_back({
                    instance.instanceId,
                    time->resumePointId,
                    ScenarioResumeReason::GameTime,
                    {}
                });
            }
        }
        else if (const auto* event = std::get_if<EventWait>(&instance.waitState))
        {
            if (std::find(input.events.begin(), input.events.end(), event->eventId)
                != input.events.end())
            {
                ready.push_back({
                    instance.instanceId,
                    event->resumePointId,
                    ScenarioResumeReason::Event,
                    event->eventId
                });
            }
        }
    }

    return ready;
}
