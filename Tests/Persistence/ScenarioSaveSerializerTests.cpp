#include "Engine/Persistence/ScenarioSaveSerializer.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <string>
#include <utility>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

ScenarioInstanceState makeInstance(
    std::string instanceId,
    std::string scenarioId,
    std::string fragmentId,
    std::string returnPointId)
{
    ScenarioInstanceState instance;
    instance.instanceId = std::move(instanceId);
    instance.scenarioId = std::move(scenarioId);
    instance.scenarioVersion = 3;
    instance.variables.set("counter", 12.5);

    VariableStore arguments;
    arguments.set("npc", std::string("anna"));

    ScriptFrame frame(
        instance.scenarioId,
        std::move(fragmentId),
        std::move(returnPointId),
        std::move(arguments));

    // Local variables are part of the frame checkpoint.
    ScriptFrame frameWithLocals(
        frame.scenarioId(),
        frame.fragmentId(),
        frame.returnPointId(),
        frame.arguments(),
        [] {
            VariableStore locals;
            locals.set("temporary", std::string("kept"));
            return locals;
        }());

    require(instance.execution.push(std::move(frameWithLocals)));
    return instance;
}

void testRoundTripGlobalsInstancesAndNestedFrames()
{
    GameState source;
    source.scenarios.globalVariables.set("score", 42.0);
    source.scenarios.globalVariables.set("player_name", std::string("Alex"));

    auto root = makeInstance("instance-1", "main", "start", "");
    require(root.execution.push(ScriptFrame(
        "dialogue", "greeting", "after_dialogue")));
    require(root.execution.push(ScriptFrame(
        "question", "ask", "after_question")));

    source.scenarios.instances.push_back(std::move(root));
    source.scenarios.instances.push_back(
        makeInstance("instance-2", "side_event", "entry", ""));

    ScenarioSaveSerializer serializer;
    SaveValue encoded;
    SaveError error;

    require(serializer.serialize(source, encoded, error));
    require(error.code == SaveErrorCode::None);

    GameState restored;
    require(serializer.deserialize(encoded, restored, error));
    require(restored.scenarios.globalVariables.size() == 2);
    require(std::get<double>(*restored.scenarios.globalVariables.find("SCORE")) == 42.0);
    require(std::get<std::string>(*restored.scenarios.globalVariables.find("PLAYER_NAME")) == "Alex");
    require(restored.scenarios.instances.size() == 2);

    const auto& restoredRoot = restored.scenarios.instances[0];
    require(restoredRoot.instanceId == "instance-1");
    require(restoredRoot.scenarioId == "main");
    require(restoredRoot.scenarioVersion == 3);
    require(std::get<double>(*restoredRoot.variables.find("counter")) == 12.5);
    require(restoredRoot.execution.depth() == 3);
    require(restoredRoot.execution.current()->scenarioId() == "question");
    require(restoredRoot.execution.current()->returnPointId() == "after_question");

    const auto popped = restoredRoot.execution.frames()[0];
    require(std::get<std::string>(*popped.locals().find("temporary")) == "kept");
    require(std::get<std::string>(*popped.arguments().find("npc")) == "anna");
}

void testWaitStatesRoundTrip()
{
    GameState source;
    auto choice = makeInstance("choice", "main", "show_choices", "");
    choice.waitState = PlayerChoiceWait{"main_choices", "after_choice"};
    source.scenarios.instances.push_back(std::move(choice));

    auto dialogue = makeInstance("dialogue", "story", "line", "");
    dialogue.waitState = ContinueWait{
        {
            {ScenarioTextKind::Narration, {}, "A line to display."},
            {ScenarioTextKind::Dialogue, "Anna", "Hello."}
        },
        "after_line"
    };
    std::get<ContinueWait>(dialogue.waitState).currentLineIndex = 1;
    source.scenarios.instances.push_back(std::move(dialogue));

    auto time = makeInstance("time", "clock", "wait_until", "");
    time.waitState = GameTimeWait{2885, "after_time"};
    source.scenarios.instances.push_back(std::move(time));

    auto event = makeInstance("event", "events", "wait_for_event", "");
    event.waitState = EventWait{"npc_arrived", "after_event"};
    source.scenarios.instances.push_back(std::move(event));

    ScenarioSaveSerializer serializer;
    SaveValue encoded;
    SaveError error;
    require(serializer.serialize(source, encoded, error));

    GameState restored;
    require(serializer.deserialize(encoded, restored, error));
    require(restored.scenarios.instances.size() == 4);

    const auto& restoredChoice = restored.scenarios.instances[0].waitState;
    require(std::holds_alternative<PlayerChoiceWait>(restoredChoice));
    require(std::get<PlayerChoiceWait>(restoredChoice).choiceSetId == "main_choices");
    require(std::get<PlayerChoiceWait>(restoredChoice).resumePointId == "after_choice");

    const auto& restoredDialogue = restored.scenarios.instances[1].waitState;
    require(std::holds_alternative<ContinueWait>(restoredDialogue));
    require(std::get<ContinueWait>(restoredDialogue).lines.size() == 2);
    require(std::get<ContinueWait>(restoredDialogue).currentLineIndex == 1);
    require(std::get<ContinueWait>(restoredDialogue).currentLine()->kind
        == ScenarioTextKind::Dialogue);
    require(std::get<ContinueWait>(restoredDialogue).currentLine()->speaker == "Anna");
    require(std::get<ContinueWait>(restoredDialogue).currentLine()->text == "Hello.");
    require(std::get<ContinueWait>(restoredDialogue).resumePointId == "after_line");

    const auto& restoredTime = restored.scenarios.instances[2].waitState;
    require(std::holds_alternative<GameTimeWait>(restoredTime));
    require(std::get<GameTimeWait>(restoredTime).targetGameMinute == 2885);
    require(std::get<GameTimeWait>(restoredTime).resumePointId == "after_time");

    const auto& restoredEvent = restored.scenarios.instances[3].waitState;
    require(std::holds_alternative<EventWait>(restoredEvent));
    require(std::get<EventWait>(restoredEvent).eventId == "npc_arrived");
    require(std::get<EventWait>(restoredEvent).resumePointId == "after_event");
}

void testPendingResumeInputRoundTrips()
{
    GameState source;
    auto choice = makeInstance("choice-resumed", "main", "after_choice", "");
    choice.pendingResumeInput = ScenarioResumeInput{
        ScenarioResumeReason::PlayerChoice, "accept"};
    source.scenarios.instances.push_back(std::move(choice));

    auto timer = makeInstance("timer-resumed", "clock", "after_time", "");
    timer.pendingResumeInput = ScenarioResumeInput{ScenarioResumeReason::GameTime, {}};
    source.scenarios.instances.push_back(std::move(timer));

    auto event = makeInstance("event-resumed", "events", "after_event", "");
    event.pendingResumeInput = ScenarioResumeInput{ScenarioResumeReason::Event, "npc_arrived"};
    source.scenarios.instances.push_back(std::move(event));

    ScenarioSaveSerializer serializer;
    SaveValue encoded;
    SaveError error;
    require(serializer.serialize(source, encoded, error));

    GameState restored;
    require(serializer.deserialize(encoded, restored, error));
    require(restored.scenarios.instances.size() == 3);
    const auto& choiceInput = restored.scenarios.instances[0].pendingResumeInput;
    require(choiceInput.has_value());
    require(choiceInput->reason == ScenarioResumeReason::PlayerChoice);
    require(choiceInput->payload == "accept");
    const auto& timeInput = restored.scenarios.instances[1].pendingResumeInput;
    require(timeInput.has_value());
    require(timeInput->reason == ScenarioResumeReason::GameTime);
    require(timeInput->payload.empty());
    const auto& eventInput = restored.scenarios.instances[2].pendingResumeInput;
    require(eventInput.has_value());
    require(eventInput->reason == ScenarioResumeReason::Event);
    require(eventInput->payload == "npc_arrived");
}

void testVersionOneDialogueWaitMigratesToNarration()
{
    GameState source;
    auto dialogue = makeInstance("legacy", "story", "line", "");
    dialogue.waitState = ContinueWait{"A legacy line.", "after_line"};
    source.scenarios.instances.push_back(std::move(dialogue));

    ScenarioSaveSerializer serializer;
    require(serializer.schemaVersion() == 2);
    require(serializer.supportsSchemaVersion(1));
    require(serializer.supportsSchemaVersion(2));
    require(!serializer.supportsSchemaVersion(3));
    SaveValue encoded;
    SaveError error;
    require(serializer.serialize(source, encoded, error));
    encoded["instances"][0]["waitState"] = {
        {"kind", "continue"},
        {"text", "A legacy line."},
        {"resumePointId", "after_line"}
    };

    GameState restored;
    require(serializer.deserializeVersioned(encoded, 1, restored, error));
    const auto& wait = std::get<ContinueWait>(
        restored.scenarios.instances.front().waitState);
    require(wait.lines.size() == 1);
    require(wait.currentLineIndex == 0);
    require(wait.currentLine()->kind == ScenarioTextKind::Narration);
    require(wait.currentLine()->text == "A legacy line.");
}

void testOldScenarioSectionWithoutWaitStateRemainsLoadable()
{
    auto instance = makeInstance("legacy", "main", "entry", "");
    ScenarioSaveSerializer serializer;
    GameState source;
    source.scenarios.instances.push_back(std::move(instance));

    SaveValue encoded;
    SaveError error;
    require(serializer.serialize(source, encoded, error));
    encoded["instances"][0].erase("waitState");

    GameState restored;
    require(serializer.deserialize(encoded, restored, error));
    require(restored.scenarios.instances.size() == 1);
    require(std::holds_alternative<NoScenarioWait>(
        restored.scenarios.instances.front().waitState));
}

void testMalformedWaitStateIsRejectedAtomically()
{
    auto instance = makeInstance("bad-wait", "main", "entry", "");
    ScenarioSaveSerializer serializer;
    GameState source;
    source.scenarios.instances.push_back(std::move(instance));

    SaveValue encoded;
    SaveError error;
    require(serializer.serialize(source, encoded, error));
    encoded["instances"][0]["waitState"] = {
        {"kind", "game_time"},
        {"targetGameMinute", -1},
        {"resumePointId", "resume"}
    };

    GameState target;
    target.scenarios.globalVariables.set("preserve", 5.0);
    require(!serializer.deserialize(encoded, target, error));
    require(target.scenarios.instances.empty());
    require(std::get<double>(*target.scenarios.globalVariables.find("preserve")) == 5.0);
}

void testInvalidPendingResumeInputIsRejectedAtomically()
{
    auto instance = makeInstance("invalid-input", "main", "entry", "");
    instance.pendingResumeInput = ScenarioResumeInput{ScenarioResumeReason::Event, "event"};
    ScenarioSaveSerializer serializer;
    GameState source;
    source.scenarios.instances.push_back(std::move(instance));
    SaveValue encoded;
    SaveError error;
    require(serializer.serialize(source, encoded, error));
    encoded["instances"][0]["pendingResumeInput"]["payload"] = "";

    GameState target;
    target.scenarios.globalVariables.set("preserve", 11.0);
    require(!serializer.deserialize(encoded, target, error));
    require(target.scenarios.instances.empty());
    require(std::get<double>(*target.scenarios.globalVariables.find("preserve")) == 11.0);
}

void testScenarioSectionIsOptional()
{
    ScenarioSaveSerializer serializer;
    require(!serializer.required());
    require(serializer.schemaVersion() == 2);
    require(serializer.sectionId() == "scenarios");
}

void testInvalidActiveInstanceIsRejectedOnSave()
{
    GameState state;
    ScenarioInstanceState invalid;
    invalid.instanceId = "empty-stack";
    invalid.scenarioId = "main";
    state.scenarios.instances.push_back(std::move(invalid));

    ScenarioSaveSerializer serializer;
    SaveValue output = {{"keep", true}};
    SaveError error;

    require(!serializer.serialize(state, output, error));
    require(output.contains("keep"));
    require(error.code == SaveErrorCode::SectionSerializationFailed);
}

void testDuplicateInstanceIdsAreRejectedOnSaveAndLoad()
{
    GameState state;
    state.scenarios.instances.push_back(makeInstance("duplicate", "one", "entry", ""));
    state.scenarios.instances.push_back(makeInstance("duplicate", "two", "entry", ""));

    ScenarioSaveSerializer serializer;
    SaveValue output;
    SaveError error;
    require(!serializer.serialize(state, output, error));

    GameState valid;
    valid.scenarios.instances.push_back(makeInstance("one", "one", "entry", ""));
    require(serializer.serialize(valid, output, error));

    output["instances"].push_back(output["instances"].front());
    GameState restored;
    require(!serializer.deserialize(output, restored, error));
    require(restored.scenarios.instances.empty());
}

void testMalformedVariableDoesNotMutateState()
{
    ScenarioSaveSerializer serializer;
    GameState source;
    source.scenarios.globalVariables.set("score", 9.0);

    SaveValue encoded;
    SaveError error;
    require(serializer.serialize(source, encoded, error));
    encoded["globalVariables"]["score"]["type"] = "unknown";

    GameState target;
    target.scenarios.globalVariables.set("keep", 77.0);
    require(!serializer.deserialize(encoded, target, error));
    require(target.scenarios.globalVariables.size() == 1);
    require(std::get<double>(*target.scenarios.globalVariables.find("keep")) == 77.0);
}

void testInvalidFrameIsRejected()
{
    ScenarioSaveSerializer serializer;
    SaveValue encoded = {
        {"globalVariables", nlohmann::json::object()},
        {"instances", nlohmann::json::array({
            {
                {"instanceId", "bad"},
                {"scenarioId", "main"},
                {"scenarioVersion", 1u},
                {"variables", nlohmann::json::object()},
                {"frames", nlohmann::json::array({
                    {
                        {"scenarioId", ""},
                        {"fragmentId", "entry"},
                        {"returnPointId", ""},
                        {"arguments", nlohmann::json::object()},
                        {"locals", nlohmann::json::object()}
                    }
                })}
            }
        })}
    };

    GameState target;
    SaveError error;
    require(!serializer.deserialize(encoded, target, error));
    require(target.scenarios.instances.empty());
}
}

int main()
{
    testRoundTripGlobalsInstancesAndNestedFrames();
    testWaitStatesRoundTrip();
    testVersionOneDialogueWaitMigratesToNarration();
    testOldScenarioSectionWithoutWaitStateRemainsLoadable();
    testPendingResumeInputRoundTrips();
    testInvalidPendingResumeInputIsRejectedAtomically();
    testMalformedWaitStateIsRejectedAtomically();
    testScenarioSectionIsOptional();
    testInvalidActiveInstanceIsRejectedOnSave();
    testDuplicateInstanceIdsAreRejectedOnSaveAndLoad();
    testMalformedVariableDoesNotMutateState();
    testInvalidFrameIsRejected();
}
