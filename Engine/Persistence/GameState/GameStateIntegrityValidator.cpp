#include "GameStateIntegrityValidator.h"

#include "../../Gameplay/Characters/CharacterStateIntegrityValidator.h"

#include <cmath>
#include <unordered_set>

namespace
{
void appendCharacterIssues(
    const std::vector<CharacterStateIntegrityIssue>& characterIssues,
    std::vector<GameStateIntegrityIssue>& issues)
{
    for (const auto& issue : characterIssues)
    {
        issues.push_back({
            GameStateIntegrityIssueType::CharacterStateInvalid,
            "characters",
            issue.characterId,
            issue.valueId
        });
    }
}
}

std::vector<GameStateIntegrityIssue> GameStateIntegrityValidator::validate(
    const GameState& state) const
{
    std::vector<GameStateIntegrityIssue> issues;

    if (state.time.dayNumber < 1)
    {
        issues.push_back({
            GameStateIntegrityIssueType::InvalidDayNumber,
            "time.dayNumber",
            {},
            {}
        });
    }

    if (state.time.minuteOfDay < 0 || state.time.minuteOfDay >= 24 * 60)
    {
        issues.push_back({
            GameStateIntegrityIssueType::InvalidMinuteOfDay,
            "time.minuteOfDay",
            {},
            {}
        });
    }

    const CharacterStateIntegrityValidator characterValidator;
    appendCharacterIssues(
        characterValidator.validate(state.characters, state.characterRelationships),
        issues);

    std::unordered_set<std::string> instanceIds;
    for (const auto& instance : state.scenarios.instances)
    {
        bool valid = !instance.instanceId.empty()
            && !instance.scenarioId.empty()
            && instance.scenarioVersion > 0
            && !instance.execution.empty()
            && instanceIds.insert(instance.instanceId).second;

        for (const auto& [name, value] : instance.variables.values())
        {
            if (name.empty())
            {
                valid = false;
                break;
            }
            if (const auto* number = std::get_if<double>(&value);
                number && !std::isfinite(*number))
            {
                valid = false;
                break;
            }
        }

        for (const auto& frame : instance.execution.frames())
        {
            if (!frame.isValid())
            {
                valid = false;
                break;
            }
        }

        const auto& wait = instance.waitState;
        if (const auto* choice = std::get_if<PlayerChoiceWait>(&wait))
            valid = valid && !choice->choiceSetId.empty()
                && !choice->resumePointId.empty();
        else if (const auto* time = std::get_if<GameTimeWait>(&wait))
            valid = valid && time->targetGameMinute >= 0
                && !time->resumePointId.empty();
        else if (const auto* event = std::get_if<EventWait>(&wait))
            valid = valid && !event->eventId.empty()
                && !event->resumePointId.empty();

        if (!valid)
        {
            issues.push_back({
                GameStateIntegrityIssueType::ScenarioStateInvalid,
                "scenarios.instances",
                instance.instanceId,
                {}
            });
        }
    }

    for (const auto& [name, value] : state.scenarios.globalVariables.values())
    {
        const auto* number = std::get_if<double>(&value);
        if (name.empty() || (number && !std::isfinite(*number)))
        {
            issues.push_back({
                GameStateIntegrityIssueType::ScenarioStateInvalid,
                "scenarios.globalVariables",
                {},
                name
            });
        }
    }

    return issues;
}
