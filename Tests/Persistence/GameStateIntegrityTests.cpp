#include "Engine/Persistence/GameState/GameStateIntegrityValidator.h"

#include <cstdlib>
#include <string>
#include <type_traits>
#include <utility>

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

void testActiveCharacterMustExist()
{
    GameState state;
    state.activeCharacterId = "missing";
    const GameStateIntegrityValidator validator;
    const auto issues = validator.validate(state);
    require(containsIssue(issues,
        GameStateIntegrityIssueType::ActiveCharacterNotFound,
        "activeCharacterId"));

    CharacterData character = makeCharacter("present");
    state.characters.byId.emplace("present", std::move(character));
    state.characterRelationships.byCharacterId.try_emplace("present");
    state.activeCharacterId = "present";
    require(validator.validate(state).empty());
}

void testInvalidScenarioWaitIsDetected()
{
    GameState state;
    ScenarioInstanceState instance;
    instance.instanceId = "event-instance";
    instance.scenarioId = "main";
    require(instance.execution.push(ScriptFrame("main", "entry")));
    instance.waitState = EventWait{"", "resume"};
    state.scenarios.instances.push_back(std::move(instance));

    const GameStateIntegrityValidator validator;
    const auto issues = validator.validate(state);
    require(containsIssue(
        issues,
        GameStateIntegrityIssueType::ScenarioStateInvalid,
        "scenarios.instances"));
}

void testPendingResumeInputRequiresNoActiveWait()
{
    GameState state;
    ScenarioInstanceState instance;
    instance.instanceId = "resumed";
    instance.scenarioId = "main";
    require(instance.execution.push(ScriptFrame("main", "next")));
    instance.waitState = EventWait{"event", "resume"};
    instance.pendingResumeInput = ScenarioResumeInput{ScenarioResumeReason::Event, "event"};
    state.scenarios.instances.push_back(std::move(instance));

    const GameStateIntegrityValidator validator;
    require(containsIssue(validator.validate(state),
        GameStateIntegrityIssueType::ScenarioStateInvalid, "scenarios.instances"));
}

void testDuplicateScenarioInstanceIdsAreDetected()
{
    GameState state;
    ScenarioInstanceState first;
    first.instanceId = "same";
    first.scenarioId = "first";
    require(first.execution.push(ScriptFrame("first", "entry")));

    ScenarioInstanceState second;
    second.instanceId = "same";
    second.scenarioId = "second";
    require(second.execution.push(ScriptFrame("second", "entry")));

    state.scenarios.instances.push_back(std::move(first));
    state.scenarios.instances.push_back(std::move(second));

    const GameStateIntegrityValidator validator;
    const auto issues = validator.validate(state);
    require(issues.size() == 1);
    require(containsIssue(
        issues,
        GameStateIntegrityIssueType::ScenarioStateInvalid,
        "scenarios.instances"));
}

void testWorldMayHaveNoInitialLocation()
{
    GameState state;
    state.world.currentLocationId.clear();

    const GameStateIntegrityValidator validator;
    require(validator.validate(state).empty());
}

void testGameStateSwapIsNoexcept()
{
    static_assert(std::is_nothrow_swappable_v<GameState>);
}

void testGameStateSwapExchangesAllSections()
{
    GameState current;
    current.world.currentLocationId = "old_location";
    current.time.dayNumber = 3;
    current.time.minuteOfDay = 120;
    current.characters.byId.emplace("old_npc", makeCharacter("old_npc"));
    current.characterRelationships.byCharacterId.try_emplace("old_npc");
    current.scenarios.globalVariables.set("old_score", 1.0);

    GameState loaded;
    loaded.world.currentLocationId = "new_location";
    loaded.time.dayNumber = 8;
    loaded.time.minuteOfDay = 900;
    loaded.characters.byId.emplace("new_npc", makeCharacter("new_npc"));
    loaded.characterRelationships.byCharacterId.try_emplace("new_npc");
    loaded.scenarios.globalVariables.set("new_score", 2.0);

    using std::swap;
    swap(current, loaded);

    require(current.world.currentLocationId == "new_location");
    require(current.time.dayNumber == 8);
    require(current.time.minuteOfDay == 900);
    require(current.characters.byId.contains("new_npc"));
    require(current.characterRelationships.byCharacterId.contains("new_npc"));
    require(current.scenarios.globalVariables.find("new_score") != nullptr);

    // The temporary now owns the former state and can be destroyed safely.
    require(loaded.world.currentLocationId == "old_location");
    require(loaded.time.dayNumber == 3);
    require(loaded.time.minuteOfDay == 120);
    require(loaded.characters.byId.contains("old_npc"));
    require(loaded.characterRelationships.byCharacterId.contains("old_npc"));
    require(loaded.scenarios.globalVariables.find("old_score") != nullptr);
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
    testActiveCharacterMustExist();
    testMultipleTimeIssuesAreReported();
    testCharacterIntegrityIssueIsIncluded();
    testInvalidScenarioWaitIsDetected();
    testDuplicateScenarioInstanceIdsAreDetected();
    testPendingResumeInputRequiresNoActiveWait();
    testWorldMayHaveNoInitialLocation();
    testGameStateSwapIsNoexcept();
    testGameStateSwapExchangesAllSections();
    testValidatorDoesNotModifyState();
}
