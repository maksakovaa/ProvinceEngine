#include "Engine/Persistence/GameState/GameStateIntegrityValidator.h"

#include <cstdlib>
#include <string>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

CharacterData makeCharacter(const std::string& id)
{
    CharacterData character;
    character.identity.id = id;
    character.identity.displayName = id;
    return character;
}

bool containsIssue(
    const std::vector<GameStateIntegrityIssue>& issues,
    GameStateIntegrityIssueType type,
    const std::string& path = {})
{
    for (const auto& issue : issues)
    {
        if (issue.type == type && (path.empty() || issue.path == path))
            return true;
    }

    return false;
}

void testDefaultStateIsValid()
{
    const GameState state;
    const GameStateIntegrityValidator validator;
    require(validator.validate(state).empty());
}

void testInvalidDayNumberIsDetected()
{
    GameState state;
    state.time.dayNumber = 0;

    const GameStateIntegrityValidator validator;
    const auto issues = validator.validate(state);

    require(issues.size() == 1);
    require(containsIssue(
        issues,
        GameStateIntegrityIssueType::InvalidDayNumber,
        "time.dayNumber"));
}

void testInvalidMinuteOfDayIsDetected()
{
    GameState state;
    state.time.minuteOfDay = 1440;

    const GameStateIntegrityValidator validator;
    const auto issues = validator.validate(state);

    require(issues.size() == 1);
    require(containsIssue(
        issues,
        GameStateIntegrityIssueType::InvalidMinuteOfDay,
        "time.minuteOfDay"));
}

void testMultipleTimeIssuesAreReported()
{
    GameState state;
    state.time.dayNumber = -1;
    state.time.minuteOfDay = -1;

    const GameStateIntegrityValidator validator;
    const auto issues = validator.validate(state);

    require(issues.size() == 2);
    require(containsIssue(issues, GameStateIntegrityIssueType::InvalidDayNumber));
    require(containsIssue(issues, GameStateIntegrityIssueType::InvalidMinuteOfDay));
}

void testCharacterIntegrityIssueIsIncluded()
{
    GameState state;
    state.characters.byId.emplace("npc_1", makeCharacter("npc_1"));

    const GameStateIntegrityValidator validator;
    const auto issues = validator.validate(state);

    require(issues.size() == 1);
    require(containsIssue(
        issues,
        GameStateIntegrityIssueType::CharacterStateInvalid,
        "characters"));

    require(issues.front().characterId == "npc_1");
}

void testWorldMayHaveNoInitialLocation()
{
    GameState state;
    state.world.currentLocationId.clear();

    const GameStateIntegrityValidator validator;
    require(validator.validate(state).empty());
}

void testValidatorDoesNotModifyState()
{
    GameState state;
    state.time.dayNumber = 0;
    state.characters.byId.emplace("npc_1", makeCharacter("npc_1"));

    const auto characterCount = state.characters.byId.size();
    const GameStateIntegrityValidator validator;
    (void)validator.validate(state);

    require(state.time.dayNumber == 0);
    require(state.characters.byId.size() == characterCount);
}

}

int main()
{
    testDefaultStateIsValid();
    testInvalidDayNumberIsDetected();
    testInvalidMinuteOfDayIsDetected();
    testMultipleTimeIssuesAreReported();
    testCharacterIntegrityIssueIsIncluded();
    testWorldMayHaveNoInitialLocation();
    testValidatorDoesNotModifyState();
}
