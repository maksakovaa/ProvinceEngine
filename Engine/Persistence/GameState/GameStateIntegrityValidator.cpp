#include "GameStateIntegrityValidator.h"

#include "../../Gameplay/Characters/CharacterStateIntegrityValidator.h"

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

    return issues;
}
