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

    if (!state.activeCharacterId.empty()
        && !state.characters.byId.contains(state.activeCharacterId))
    {
        issues.push_back({
            GameStateIntegrityIssueType::ActiveCharacterNotFound,
            "activeCharacterId",
            state.activeCharacterId,
            {}
        });
    }

    const CharacterStateIntegrityValidator characterValidator;
    appendCharacterIssues(
        characterValidator.validate(state.characters, state.characterRelationships),
        issues);

    const auto variablesAreValid = [](const VariableStore& variables)
    {
        for (const auto& [name, value] : variables.values())
        {
            if (name.empty())
                return false;

            if (const auto* number = std::get_if<double>(&value);
                number && !std::isfinite(*number))
                return false;
        }
        return true;
    };

    if (!variablesAreValid(state.scenarios.globalVariables))
    {
        issues.push_back({
            GameStateIntegrityIssueType::ScenarioStateInvalid,
            "scenarios.globalVariables",
            {},
            {}
        });
    }

    std::unordered_set<std::string> instanceIds;
    for (const auto& instance : state.scenarios.instances)
    {
        bool valid = !instance.instanceId.empty()
            && !instance.scenarioId.empty()
            && instance.scenarioVersion > 0
            && !instance.execution.empty()
            && instanceIds.insert(instance.instanceId).second
            && variablesAreValid(instance.variables);

        for (const auto& frame : instance.execution.frames())
        {
            if (!frame.isValid()
                || !variablesAreValid(frame.arguments())
                || !variablesAreValid(frame.locals()))
            {
                valid = false;
                break;
            }
        }

        if (instance.pendingResumeInput)
        {
            const auto& input = *instance.pendingResumeInput;
            bool validPayload = false;
            switch (input.reason)
            {
            case ScenarioResumeReason::PlayerChoice:
            case ScenarioResumeReason::Event:
                validPayload = !input.payload.empty();
                break;
            case ScenarioResumeReason::GameTime:
            case ScenarioResumeReason::PlayerContinue:
                validPayload = input.payload.empty();
                break;
            }
            valid = valid && validPayload
                && std::holds_alternative<NoScenarioWait>(instance.waitState);
        }

        const auto& wait = instance.waitState;
        if (const auto* choice = std::get_if<PlayerChoiceWait>(&wait))
            valid = valid && !choice->choiceSetId.empty()
                && !choice->resumePointId.empty();
        else if (const auto* dialogue = std::get_if<ContinueWait>(&wait))
        {
            valid = valid && !dialogue->lines.empty()
                && dialogue->currentLineIndex < dialogue->lines.size()
                && !dialogue->resumePointId.empty();
            for (const auto& line : dialogue->lines)
            {
                valid = valid && !line.text.empty()
                    && (line.kind == ScenarioTextKind::Narration
                        ? line.speaker.empty()
                        : line.kind == ScenarioTextKind::Dialogue
                            && !line.speaker.empty());
            }
        }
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

    return issues;
}
