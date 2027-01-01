#include "Game/GameApplication.h"
#include "Engine/Gameplay/Scenarios/ScenarioCoverageReportFileStorage.h"

#include <nlohmann/json.hpp>
#include "Engine/Gameplay/Scenarios/ScenarioInstruction.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace
{
ScenarioTask completeScenarioFragment(ScriptExecutionContext)
{
    co_yield CompleteInstruction{};
}

ScenarioTask waitForDoorFragment(ScriptExecutionContext)
{
    co_yield WaitForEventInstruction{"door_opened", "after-door"};
}

ScenarioTask waitForSuiteDoorFragment(ScriptExecutionContext)
{
    co_yield WaitForEventInstruction{"door_opened", "finish"};
}

ScenarioTask waitForChoiceFragment(ScriptExecutionContext)
{
    co_yield WaitForChoiceInstruction{"main-choice", "after-choice"};
}

void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

class DenyDeclineEvaluator final : public IChoiceAvailabilityEvaluator
{
public:
    bool isAvailable(
        const ChoiceAvailabilityQuery& query) const noexcept override
    {
        return query.optionId != "decline";
    }
};

class TemporaryDirectory final
{
public:
    TemporaryDirectory()
    {
        static std::atomic_uint64_t counter{0};
        const auto timestamp =
            std::chrono::steady_clock::now().time_since_epoch().count();
        m_path = std::filesystem::temp_directory_path()
            / ("province-engine-app-save-" + std::to_string(timestamp)
               + "-" + std::to_string(counter.fetch_add(1)));
        std::filesystem::create_directories(m_path);
    }

    ~TemporaryDirectory()
    {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
    }

    const std::filesystem::path& path() const noexcept { return m_path; }

private:
    std::filesystem::path m_path;
};

void requireCharacterEquals(
    const CharacterData& actual,
    const CharacterData& expected)
{
    require(actual.identity.id == expected.identity.id,
            "character ID restored");
    require(actual.identity.displayName == expected.identity.displayName,
            "character display name restored");
    require(actual.attributes.values == expected.attributes.values,
            "character attributes restored");

    require(actual.needs.food == expected.needs.food,
            "character food restored");
    require(actual.needs.water == expected.needs.water,
            "character water restored");
    require(actual.needs.energy == expected.needs.energy,
            "character energy restored");

    require(actual.needsProgress.hungryTime == expected.needsProgress.hungryTime,
            "hungry time restored");
    require(actual.needsProgress.noSleepTime == expected.needsProgress.noSleepTime,
            "no-sleep time restored");

    require(actual.rest.isSleeping == expected.rest.isSleeping,
            "sleep state restored");
    require(actual.condition.health == expected.condition.health,
            "health restored");
    require(actual.condition.mood == expected.condition.mood,
            "mood restored");
}

void testGameApplicationFullSaveLoadCycle()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());
    require(application.initializePersistence(),
            "application persistence initializes without SDL window");

    auto& context = application.context();
    require(context.world().setCurrentLocationId("beach"),
            "set initial location");

    CharacterData character;
    character.identity.id = "npc-1";
    character.identity.displayName = "Test NPC";
    character.attributes.values = {
        {"strength", 13},
        {"charm", 8}
    };
    character.needs = {20, 19, 21};
    character.needsProgress = {2, 1};
    character.rest.isSleeping = false;
    character.condition = {93, 81};

    require(context.characterManagement().registerCharacter(character),
            "register NPC through application context");

    auto* registered = context.characters().find("npc-1");
    require(registered != nullptr, "registered NPC can be found");

    require(context.time().advanceMinutes(125, *registered),
            "advance game time before save");
    require(context.characterRelationships().setValue(
                "npc-1", "trust", 67) == RelationshipOperationResult::Success,
            "set relationship metric before save");
    require(context.characterRelationships().setValue(
                "npc-1", "affection", -4) == RelationshipOperationResult::Success,
            "set second relationship metric before save");

    const CharacterData expectedCharacter = *registered;
    const int expectedDay = context.time().dayNumber();
    const int expectedMinute = context.time().minuteOfDay();

    require(application.createSaveSlot("integration", "Full cycle test").succeeded(),
            "create named save slot through GameApplication");
    require(application.saveSlotExists("integration"),
            "application reports created slot");

    SaveSlotInfo info;
    require(application.getSaveSlotInfo("integration", info).succeeded(),
            "read created slot information");
    require(info.title == "Full cycle test",
            "slot title is available through GameApplication");
    require(info.gameVersion == PROVINCE_GAME_VERSION,
            "slot game version is available through GameApplication");

    // Change every persistent subsystem after the save.
    require(context.world().setCurrentLocationId("city"),
            "change location after save");

    auto* changedCharacter = context.characters().find("npc-1");
    require(changedCharacter != nullptr, "NPC remains registered");
    changedCharacter->identity.displayName = "Changed NPC";
    changedCharacter->attributes.values["strength"] = 2;
    changedCharacter->attributes.values["new_attribute"] = 99;
    changedCharacter->needs = {3, 4, 5};
    changedCharacter->needsProgress = {9, 8};
    changedCharacter->rest.isSleeping = true;
    changedCharacter->condition = {20, 30};

    require(context.characterRelationships().setValue(
                "npc-1", "trust", 1) == RelationshipOperationResult::Success,
            "change relationship after save");
    require(context.characterRelationships().removeValue(
                "npc-1", "affection") == RelationshipOperationResult::Success,
            "remove relationship metric after save");
    require(context.time().advanceMinutes(90, *changedCharacter),
            "advance time after save");

    require(context.world().currentLocationId() == "city",
            "live location changed before load");
    require(context.time().minuteOfDay() != expectedMinute,
            "live time changed before load");

    require(application.loadSlot("integration").succeeded(),
            "load slot through GameApplication");

    require(context.world().currentLocationId() == "beach",
            "world state restored through application");
    require(context.time().dayNumber() == expectedDay,
            "day number restored through application");
    require(context.time().minuteOfDay() == expectedMinute,
            "minute of day restored through application");

    const auto* restoredCharacter = context.characters().find("npc-1");
    require(restoredCharacter != nullptr,
            "NPC registration restored through application");
    requireCharacterEquals(*restoredCharacter, expectedCharacter);

    const auto trust = context.characterRelationships().getValue(
        "npc-1", "trust");
    require(trust.result == RelationshipOperationResult::Success
            && trust.value == 67,
            "NPC-to-player trust restored");

    const auto affection = context.characterRelationships().getValue(
        "npc-1", "affection");
    require(affection.result == RelationshipOperationResult::Success
            && affection.value == -4,
            "second NPC-to-player metric restored");
}

void testFailedApplicationLoadKeepsLiveState()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());
    require(application.initializePersistence(),
            "application persistence initializes for failed-load test");

    auto& context = application.context();
    require(context.world().setCurrentLocationId("keep-location"),
            "set live location");

    CharacterData character;
    character.identity.id = "npc-keep";
    character.identity.displayName = "Keep NPC";
    require(context.characterManagement().registerCharacter(character),
            "register live character");

    const auto brokenPath = directory.path() / "broken.sav";
    std::ofstream(brokenPath) << "{broken";

    const auto result = application.loadSlot("broken");
    require(!result.succeeded(), "corrupt application slot load fails");
    require(context.world().currentLocationId() == "keep-location",
            "failed load preserves world state");
    require(context.characters().find("npc-keep") != nullptr,
            "failed load preserves character registry");
}

void testRepeatedSaveLoadAndSlotOverwriteCycles()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());
    require(application.initializePersistence(),
            "initialize application for repeated cycles");

    auto& context = application.context();
    require(context.world().setCurrentLocationId("initial-location"),
            "set initial location for repeated cycles");

    CharacterData character;
    character.identity.id = "cycle-npc";
    character.identity.displayName = "Cycle NPC";
    character.needs = {18, 17, 16};
    character.condition = {90, 75};
    require(context.characterManagement().registerCharacter(character),
            "register NPC for repeated cycles");

    require(context.characterRelationships().setValue(
                "cycle-npc", "trust", 10) == RelationshipOperationResult::Success,
            "set initial relationship for repeated cycles");

    require(application.createSaveSlot("cycle", "Persistent title").succeeded(),
            "create slot before repeated cycles");

    SaveSlotInfo initialInfo;
    require(application.getSaveSlotInfo("cycle", initialInfo).succeeded(),
            "read initial repeated-cycle slot info");

    for (int iteration = 1; iteration <= 5; ++iteration)
    {
        const std::string location = "location-" + std::to_string(iteration);
        require(context.world().setCurrentLocationId(location),
                "change location before repeated-cycle save");

        auto* npc = context.characters().find("cycle-npc");
        require(npc != nullptr, "NPC exists before repeated-cycle save");
        npc->identity.displayName = "Cycle NPC " + std::to_string(iteration);
        npc->needs.food = 18 - iteration;
        npc->condition.mood = 75 + iteration;

        const int relationshipValue = iteration * 11;
        require(context.characterRelationships().setValue(
                    "cycle-npc", "trust", relationshipValue)
                    == RelationshipOperationResult::Success,
                "update relationship before repeated-cycle save");

        require(application.saveSlot("cycle").succeeded(),
                "overwrite slot in repeated-cycle save");

        const std::string transientLocation =
            "transient-" + std::to_string(iteration);
        require(context.world().setCurrentLocationId(transientLocation),
                "change location after repeated-cycle save");
        npc = context.characters().find("cycle-npc");
        require(npc != nullptr, "NPC exists before repeated-cycle load");
        npc->identity.displayName = "Transient NPC";
        npc->needs.food = 0;
        require(context.characterRelationships().setValue(
                    "cycle-npc", "trust", -iteration)
                    == RelationshipOperationResult::Success,
                "change relationship after repeated-cycle save");

        require(application.loadSlot("cycle").succeeded(),
                "load slot in repeated-cycle save");

        require(context.world().currentLocationId() == location,
                "repeated cycle restores location");
        const auto* restoredNpc = context.characters().find("cycle-npc");
        require(restoredNpc != nullptr, "repeated cycle restores NPC");
        require(restoredNpc->identity.displayName
                    == "Cycle NPC " + std::to_string(iteration),
                "repeated cycle restores character data");
        require(restoredNpc->needs.food == 18 - iteration,
                "repeated cycle restores character needs");
        require(restoredNpc->condition.mood == 75 + iteration,
                "repeated cycle restores character condition");

        const auto trust = context.characterRelationships().getValue(
            "cycle-npc", "trust");
        require(trust.result == RelationshipOperationResult::Success
                    && trust.value == relationshipValue,
                "repeated cycle restores relationship value");

        SaveSlotInfo currentInfo;
        require(application.getSaveSlotInfo("cycle", currentInfo).succeeded(),
                "read slot info after repeated overwrite");
        require(currentInfo.title == "Persistent title",
                "repeated overwrite preserves user title");
        require(currentInfo.createdAt == initialInfo.createdAt,
                "repeated overwrite preserves creation timestamp");
        require(currentInfo.updatedAt >= initialInfo.updatedAt,
                "repeated overwrite keeps update timestamp monotonic");
        require(currentInfo.gameVersion == initialInfo.gameVersion,
                "repeated overwrite preserves current game version");
    }
}

void testCorruptSectionsDoNotPartiallyMutateApplicationState()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());
    require(application.initializePersistence(),
            "initialize application for corrupt-section tests");

    auto& context = application.context();
    require(context.world().setCurrentLocationId("saved-location"),
            "set source location for corrupt-section tests");

    CharacterData character;
    character.identity.id = "atomic-npc";
    character.identity.displayName = "Saved NPC";
    character.needs = {17, 16, 15};
    character.condition = {88, 72};
    require(context.characterManagement().registerCharacter(character),
            "register NPC for corrupt-section tests");

    require(context.characterRelationships().setValue(
                "atomic-npc", "trust", 42) == RelationshipOperationResult::Success,
            "set source relationship for corrupt-section tests");

    const auto validPath = directory.path() / "valid-source.sav";
    require(application.saveGame(validPath).succeeded(),
            "write valid source document for corruption tests");

    nlohmann::json sourceDocument;
    {
        std::ifstream input(validPath);
        require(static_cast<bool>(input), "open valid source document");
        input >> sourceDocument;
    }

    // Install a distinct live state. Every failed load below must preserve it.
    require(context.world().setCurrentLocationId("live-location"),
            "set live location before corruption tests");
    auto* liveNpc = context.characters().find("atomic-npc");
    require(liveNpc != nullptr, "find live NPC before corruption tests");
    liveNpc->identity.displayName = "Live NPC";
    liveNpc->needs.food = 6;
    require(context.time().advanceMinutes(37, *liveNpc),
            "set live time before corruption tests");
    require(context.characterRelationships().setValue(
                "atomic-npc", "trust", 999) == RelationshipOperationResult::Success,
            "set live relationship before corruption tests");

    const int expectedDay = context.time().dayNumber();
    const int expectedMinute = context.time().minuteOfDay();

    struct Corruption
    {
        const char* fileName;
        void (*mutate)(nlohmann::json&);
    };

    const Corruption corruptions[] = {
        {
            "corrupt-world.sav",
            [](nlohmann::json& document)
            {
                document["sections"]["world"]["data"]["currentLocationId"] = 123;
            }
        },
        {
            "corrupt-time.sav",
            [](nlohmann::json& document)
            {
                document["sections"]["time"]["data"]["minuteOfDay"] = 1440;
            }
        },
        {
            "corrupt-characters.sav",
            [](nlohmann::json& document)
            {
                document["sections"]["characters"]["data"][0]["needs"]["food"] = "invalid";
            }
        },
        {
            "corrupt-relationships.sav",
            [](nlohmann::json& document)
            {
                document["sections"]["characterRelationships"]["data"]
                        ["atomic-npc"]["trust"] = "invalid";
            }
        }
    };

    for (const auto& corruption : corruptions)
    {
        auto corruptedDocument = sourceDocument;
        corruption.mutate(corruptedDocument);

        const auto corruptedPath = directory.path() / corruption.fileName;
        {
            std::ofstream output(corruptedPath);
            require(static_cast<bool>(output), "open corrupted document for writing");
            output << corruptedDocument.dump(2);
            require(static_cast<bool>(output), "write corrupted document");
        }

        const auto result = application.loadGame(corruptedPath);
        require(!result.succeeded(),
                "corrupt section load is rejected");

        require(context.world().currentLocationId() == "live-location",
                "failed section load preserves world state");
        require(context.time().dayNumber() == expectedDay,
                "failed section load preserves day number");
        require(context.time().minuteOfDay() == expectedMinute,
                "failed section load preserves minute of day");

        const auto* unchangedNpc = context.characters().find("atomic-npc");
        require(unchangedNpc != nullptr,
                "failed section load preserves character registration");
        require(unchangedNpc->identity.displayName == "Live NPC",
                "failed section load preserves character identity");
        require(unchangedNpc->needs.food == 6,
                "failed section load preserves character needs");

        const auto trust = context.characterRelationships().getValue(
            "atomic-npc", "trust");
        require(trust.result == RelationshipOperationResult::Success
                    && trust.value == 999,
                "failed section load preserves relationship state");
    }
}

}

void testGameApplicationExposesAvailableChoicePresentation()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());

    auto& registry = application.scenarioRegistry();
    require(registry.registerScenario({
                "choice-presentation-scenario", 1, {"start", "after-choice"}})
                == ScenarioRegistrationStatus::Registered,
            "register choice presentation scenario");
    require(registry.registerFragmentFactory(
                "choice-presentation-scenario", 1, "start", &waitForChoiceFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register choice presentation fragment");
    require(registry.registerFragmentFactory(
                "choice-presentation-scenario", 1, "after-choice", &completeScenarioFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register choice presentation continuation");

    require(application.choiceRegistry().registerChoiceSet({
                "main-choice",
                {
                    {"accept", "Accept the invitation", true, std::nullopt},
                    {"decline", "Decline the invitation", true, std::nullopt}
                }
            }) == ChoiceRegistrationStatus::Registered,
            "register choice presentation options");
    application.setChoiceAvailabilityEvaluator(
        std::make_shared<DenyDeclineEvaluator>());

    require(!application.currentScenarioChoice().has_value(),
            "no presentation is exposed before the scenario reaches a choice wait");

    require(application.startScenario(
                "choice-presentation-instance",
                "choice-presentation-scenario", 1, "start").succeeded(),
            "start choice presentation scenario");
    const auto execution = application.processScenarios();
    require(execution.runs.size() == 1
                && execution.runs.front().status == ScenarioRunStatus::Waiting,
            "scenario reaches the choice wait");

    const auto presentation = application.currentScenarioChoice();
    require(presentation.has_value(),
            "application exposes the active choice presentation");
    require(presentation->instanceId == "choice-presentation-instance"
                && presentation->scenarioId == "choice-presentation-scenario"
                && presentation->choiceSetId == "main-choice"
                && presentation->resumePointId == "after-choice",
            "presentation identifies the exact waiting scenario continuation");
    require(presentation->options.size() == 1
                && presentation->options.front().optionId == "accept",
            "presentation contains only options allowed by the availability evaluator");
}

void testGameApplicationScenarioIntegration()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());

    auto& registry = application.scenarioRegistry();
    require(registry.registerScenario({"integration-scenario", 1, {"start"}})
                == ScenarioRegistrationStatus::Registered,
            "register scenario definition through application");
    require(registry.registerFragmentFactory(
                "integration-scenario", 1, "start", &completeScenarioFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register scenario fragment factory through application");

    const auto started = application.startScenario(
        "integration-instance", "integration-scenario", 1, "start");
    require(started.succeeded(), "start scenario through application");

    ScenarioExecutionInput input;
    input.runnableInstanceIds.push_back(started.instanceId);
    const auto execution = application.processScenarios(input, 4, 4);
    require(execution.runs.size() == 1,
            "application dispatches scenario execution");
    require(execution.runs.front().status == ScenarioRunStatus::Completed,
            "application completes registered scenario");
    require(execution.trace.size() == 1
                && execution.trace.front().kind == ScenarioTraceEventKind::Complete,
            "execution result exposes current trace");
    require(application.scenarioExecutionTrace().size() == 1,
            "application retains cumulative execution trace");
    const auto& coverage = application.scenarioCoverageReports();
    require(coverage.size() == 1
                && coverage.front().observedFragmentCount == 1
                && coverage.front().totalFragmentCount == 1,
            "application exposes coverage for registered scenario definitions");

    const auto reportPath = directory.path() / "diagnostics" / "coverage.json";
    const auto exported = application.exportScenarioCoverageReport(reportPath);
    require(exported.succeeded(),
            "application exports current coverage report to a file");
    const auto imported = ScenarioCoverageReportFileStorage{}.read(reportPath);
    require(imported.succeeded() && imported.reports.size() == 1,
            "application export can be read by the coverage file service");
    require(imported.reports.front().scenarioId == "integration-scenario"
                && imported.reports.front().observedFragmentCount == 1,
            "exported report reflects the current application trace");
    application.clearScenarioExecutionTrace();
    require(application.scenarioExecutionTrace().empty(),
            "application trace can be explicitly cleared");
    require(application.scenarioCoverageReports().front().observedFragmentCount == 0,
            "coverage reflects trace clearing");
}

void testGameApplicationQueuesStartedScenariosAndRetainsBudgetWork()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());

    auto& registry = application.scenarioRegistry();
    require(registry.registerScenario({"budget-scenario", 1, {"start"}})
                == ScenarioRegistrationStatus::Registered,
            "register budget scenario");
    require(registry.registerFragmentFactory(
                "budget-scenario", 1, "start", &completeScenarioFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register budget scenario fragment");

    require(application.startScenario("budget-one", "budget-scenario", 1, "start")
                .succeeded(),
            "start first budget scenario");
    require(application.startScenario("budget-two", "budget-scenario", 1, "start")
                .succeeded(),
            "start second budget scenario");

    const auto firstFrame = application.processScenarios({}, 4, 1);
    require(firstFrame.runs.size() == 1,
            "instruction budget runs only one scenario in first frame");
    require(firstFrame.deferredRunnableInstanceIds.size() == 1,
            "remaining runnable scenario is retained");

    const auto secondFrame = application.processScenarios({}, 4, 1);
    require(secondFrame.runs.size() == 1,
            "deferred scenario runs on next frame");
    require(secondFrame.runs.front().status == ScenarioRunStatus::Completed,
            "deferred scenario completes on next frame");
}

void testGameApplicationQueuesEventsForWaitingScenarios()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());

    auto& registry = application.scenarioRegistry();
    require(registry.registerScenario(
                {"event-scenario", 1, {"wait-for-door", "after-door"}})
                == ScenarioRegistrationStatus::Registered,
            "register event scenario");
    require(registry.registerFragmentFactory(
                "event-scenario", 1, "wait-for-door", &waitForDoorFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register event wait fragment");
    require(registry.registerFragmentFactory(
                "event-scenario", 1, "after-door", &completeScenarioFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register event continuation fragment");

    require(application.startScenario(
                "event-instance", "event-scenario", 1, "wait-for-door")
                .succeeded(),
            "start event scenario");

    const auto waiting = application.processScenarios();
    require(waiting.runs.size() == 1
                && waiting.runs.front().status == ScenarioRunStatus::Waiting,
            "scenario enters event wait");

    require(application.queueScenarioEvent("door_opened"),
            "queue event for scenario");
    const auto resumed = application.processScenarios();
    require(resumed.scheduling.processed.size() == 1
                && resumed.scheduling.processed.front().status
                    == ScenarioResumeStatus::Resumed,
            "queued event resumes waiting scenario");
    require(resumed.runs.size() == 1
                && resumed.runs.front().status == ScenarioRunStatus::Completed,
            "resumed scenario continues during same execution cycle");
}

void testGameApplicationQueuesPlayerChoices()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());

    require(application.choiceRegistry().registerChoiceSet({
                "main-choice",
                {{"accept", "Accept"}, {"decline", "Decline"}}})
                == ChoiceRegistrationStatus::Registered,
            "register player-visible choice set");

    auto& registry = application.scenarioRegistry();
    require(registry.registerScenario(
                {"choice-scenario", 1, {"wait-for-choice", "after-choice"}})
                == ScenarioRegistrationStatus::Registered,
            "register choice scenario");
    require(registry.registerFragmentFactory(
                "choice-scenario", 1, "wait-for-choice", &waitForChoiceFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register choice wait fragment");
    require(registry.registerFragmentFactory(
                "choice-scenario", 1, "after-choice", &completeScenarioFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register choice continuation fragment");

    require(application.startScenario(
                "choice-instance", "choice-scenario", 1, "wait-for-choice")
                .succeeded(),
            "start choice scenario");

    const auto waiting = application.processScenarios();
    require(waiting.runs.size() == 1
                && waiting.runs.front().status == ScenarioRunStatus::Waiting,
            "scenario enters player-choice wait");

    const auto available = application.availableChoiceOptions(
        "choice-instance", "main-choice");
    require(available.succeeded() && available.options.size() == 2,
            "application exposes registered options while waiting");

    application.setChoiceAvailabilityEvaluator(
        std::make_shared<DenyDeclineEvaluator>());
    const auto dynamicallyFiltered = application.availableChoiceOptions(
        "choice-instance", "main-choice");
    require(dynamicallyFiltered.succeeded()
                && dynamicallyFiltered.options.size() == 1
                && dynamicallyFiltered.options.front().optionId == "accept",
            "application exposes dynamically available options");

    const auto deniedChoice = application.dispatchPlayerAction(
        SelectScenarioOptionAction{
            "choice-instance", "main-choice", "decline"});
    require(deniedChoice.status == PlayerActionStatus::InvalidOption,
            "dispatch rejects a dynamically unavailable option");

    application.setChoiceAvailabilityEvaluator(nullptr);

    const auto invalidChoice = application.dispatchPlayerAction(
        SelectScenarioOptionAction{"", "main-choice", "accept"});
    require(invalidChoice.status == PlayerActionStatus::InvalidAction,
            "reject malformed player action");

    const auto wrongChoice = application.dispatchPlayerAction(
        SelectScenarioOptionAction{
            "choice-instance", "different-choice", "accept"});
    require(wrongChoice.status == PlayerActionStatus::ChoiceSetMismatch,
            "reject action for a different choice set");

    const auto unknownOption = application.dispatchPlayerAction(
        SelectScenarioOptionAction{
            "choice-instance", "main-choice", "not-registered"});
    require(unknownOption.status == PlayerActionStatus::InvalidOption,
            "reject option absent from registered choice set");

    const auto acceptedChoice = application.dispatchPlayerAction(
        SelectScenarioOptionAction{
            "choice-instance", "main-choice", "accept"});
    require(acceptedChoice.accepted(),
            "presentation action dispatch accepts the active player choice");

    const auto duplicateChoice = application.dispatchPlayerAction(
        SelectScenarioOptionAction{
            "missing-instance", "main-choice", "accept"});
    require(duplicateChoice.status == PlayerActionStatus::ScenarioNotWaiting,
            "reject action for an unknown or non-waiting scenario");
    const auto resumed = application.processScenarios();
    require(resumed.scheduling.processed.size() == 1
                && resumed.scheduling.processed.front().status
                    == ScenarioResumeStatus::Resumed,
            "player choice resumes waiting scenario");
    require(resumed.runs.size() == 1
                && resumed.runs.front().status == ScenarioRunStatus::Completed,
            "scenario continues after player choice");
}


void testGameApplicationLoadsScenarioContentAtomically()
{
    TemporaryDirectory directory;
    const auto definitions = directory.path() / "scenarios.json";
    std::ofstream(definitions) << R"({
        "schemaVersion": 1,
        "scenarios": [
            {"id": "loaded-scenario", "version": 1,
             "fragments": ["start", "finish"],
             "graph": {
                 "entries": ["start"],
                 "transitions": [{"from": "start", "to": "finish"}],
                 "terminals": ["finish"]
             }}
        ]
    })";

    GameApplication application(directory.path());
    require(application.configureScenarioContent(
                definitions,
                [](ScenarioRegistry& registry)
                {
                    require(registry.registerFragmentFactory(
                                "loaded-scenario", 1, "start",
                                &waitForDoorFragment)
                                == ScenarioFragmentRegistrationStatus::Registered,
                            "bind start factory to loaded definition");
                    require(registry.registerFragmentFactory(
                                "loaded-scenario", 1, "finish",
                                &completeScenarioFragment)
                                == ScenarioFragmentRegistrationStatus::Registered,
                            "bind finish factory to loaded definition");
                }),
            "configure scenario content source");
    require(application.initializeScenarioContent(),
            "initialize scenario content without SDL");
    require(application.scenarioRegistry().hasCompleteFactoryCoverage(),
            "all JSON fragments have C++ factories");
    require(application.scenarioGraphDiagnostics().size() == 1
                && !application.scenarioGraphDiagnostics().front().hasDiagnostics(),
            "valid graph metadata is analyzed during startup");
    require(application.startScenario(
                "loaded-instance", "loaded-scenario", 1, "start").succeeded(),
            "start scenario loaded from JSON");
}


void testGameApplicationRejectsInvalidScenarioGraph()
{
    TemporaryDirectory directory;
    const auto definitions = directory.path() / "scenarios.json";
    std::ofstream(definitions) << R"({
        "schemaVersion": 1,
        "scenarios": [{
            "id": "broken-graph",
            "version": 1,
            "fragments": ["start", "finish"],
            "graph": {
                "entries": ["missing"],
                "transitions": [{"from": "start", "to": "finish"}],
                "terminals": ["finish"]
            }
        }]
    })";

    GameApplication application(directory.path());
    require(application.configureScenarioContent(
                definitions,
                [](ScenarioRegistry& registry)
                {
                    require(registry.registerFragmentFactory(
                                "broken-graph", 1, "start",
                                &waitForDoorFragment)
                                == ScenarioFragmentRegistrationStatus::Registered,
                            "register graph start factory");
                    require(registry.registerFragmentFactory(
                                "broken-graph", 1, "finish",
                                &completeScenarioFragment)
                                == ScenarioFragmentRegistrationStatus::Registered,
                            "register graph finish factory");
                }),
            "configure invalid graph content");
    require(!application.initializeScenarioContent(),
            "unknown graph entry prevents scenario content initialization");
    require(application.scenarioRegistry().empty(),
            "invalid graph does not mutate live scenario registry");
}

void testGameApplicationRejectsIncompleteScenarioContent()
{
    TemporaryDirectory directory;
    const auto definitions = directory.path() / "scenarios.json";
    std::ofstream(definitions) << R"({
        "schemaVersion": 1,
        "scenarios": [
            {"id": "incomplete", "version": 1,
             "fragments": ["start", "missing"]}
        ]
    })";

    GameApplication application(directory.path());
    require(application.configureScenarioContent(
                definitions,
                [](ScenarioRegistry& registry)
                {
                    require(registry.registerFragmentFactory(
                                "incomplete", 1, "start",
                                &completeScenarioFragment)
                                == ScenarioFragmentRegistrationStatus::Registered,
                            "register partial scenario factory set");
                }),
            "configure incomplete scenario content");
    require(!application.initializeScenarioContent(),
            "incomplete factory binding prevents content initialization");
    require(application.scenarioRegistry().empty(),
            "failed content initialization does not mutate live registry");
    require(application.startScenario(
                "blocked", "incomplete", 1, "start").status
                == ScenarioStartStatus::ScenarioContentNotReady,
            "scenario execution is blocked until content is ready");
}

void testGameApplicationScenarioReadinessDiagnostics()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());
    auto& registry = application.scenarioRegistry();
    ScenarioDefinition definition{
        "readiness-scenario", 1, {"wait", "finish"},
        ScenarioGraphMetadata{
            {"wait"},
            {{"wait", "finish", true}},
            {"finish"}}};
    require(registry.registerScenario(definition)
                == ScenarioRegistrationStatus::Registered,
            "register readiness scenario graph");
    require(registry.registerFragmentFactory(
                "readiness-scenario", 1, "wait", &waitForDoorFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register readiness wait factory");
    require(registry.registerFragmentFactory(
                "readiness-scenario", 1, "finish", &completeScenarioFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register readiness terminal factory");

    auto reports = application.scenarioTestReadinessReports();
    require(reports.size() == 1
                && reports.front().status == ScenarioTestReadinessStatus::Incomplete,
            "missing test signal binding is reported as incomplete");
    require(reports.front().requiredSignalTransitionCount == 1
                && reports.front().boundSignalTransitionCount == 0,
            "readiness report counts unbound signal transitions");

    ScenarioTransitionSignal binding;
    binding.fromFragmentId = "wait";
    binding.toFragmentId = "finish";
    binding.signal.events.push_back("door_opened");
    require(application.configureScenarioTestSignals(
                "readiness-scenario", 1, {binding}),
            "configure external signal for scenario test path");
    reports = application.scenarioTestReadinessReports();
    require(reports.size() == 1
                && reports.front().status == ScenarioTestReadinessStatus::Ready,
            "complete signal configuration makes scenario test-ready");
    require(reports.front().boundSignalTransitionCount == 1
                && reports.front().generatedPathCount > 0,
            "readiness report includes signal binding and generated paths");

    auto invalidBinding = binding;
    invalidBinding.toFragmentId = "unknown";
    require(!application.configureScenarioTestSignals(
                "readiness-scenario", 1, {invalidBinding}),
            "reject signal binding for an undeclared transition");
    require(application.scenarioRegistry().find("readiness-scenario", 1) != nullptr,
            "readiness analysis does not gate or mutate runtime scenario content");
}

void testGameApplicationRunsScenarioValidationSuite()
{
    TemporaryDirectory directory;
    GameApplication application(directory.path());
    auto& registry = application.scenarioRegistry();
    ScenarioDefinition definition{
        "suite-scenario", 1, {"wait", "finish"},
        ScenarioGraphMetadata{
            {"wait"},
            {{"wait", "finish", true}},
            {"finish"}}};
    require(registry.registerScenario(definition)
                == ScenarioRegistrationStatus::Registered,
            "register suite scenario graph");
    require(registry.registerFragmentFactory(
                "suite-scenario", 1, "wait", &waitForSuiteDoorFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register suite wait factory");
    require(registry.registerFragmentFactory(
                "suite-scenario", 1, "finish", &completeScenarioFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register suite terminal factory");

    ScenarioTransitionSignal binding;
    binding.fromFragmentId = "wait";
    binding.toFragmentId = "finish";
    binding.signal.events.push_back("door_opened");
    require(application.configureScenarioTestSignals(
                "suite-scenario", 1, {binding}),
            "configure suite event signal");

    const auto report = application.validateRegisteredScenarios();
    require(report.scenarios.size() == 1 && report.passedCount == 1,
            "validation suite executes the generated scenario path");
    require(report.allPassed(),
            "suite reports success when every scenario passes");
    require(report.scenarios.front().validation.status
                == ScenarioValidationStatus::Passed,
            "suite retains detailed validation result");
    require(report.scenarios.front().validation.coverage.observedTransitionCount == 1,
            "suite exposes transition coverage from runtime execution");
    require(application.scenarioExecutionTrace().empty(),
            "offline validation does not modify live execution trace");

    const auto reportPath = directory.path() / "scenario-validation.json";
    const auto exportResult = application.exportScenarioValidationSuiteReport(reportPath);
    require(exportResult.succeeded(),
            "application exports scenario validation suite report");
    nlohmann::json exported;
    {
        std::ifstream input(reportPath);
        require(static_cast<bool>(input), "open exported scenario validation report");
        input >> exported;
    }
    require(exported["formatVersion"] == 1
                && exported["summary"]["scenarioCount"] == 1
                && exported["summary"]["passedCount"] == 1
                && exported["summary"]["allPassed"] == true,
            "validation report contains aggregate suite statistics");
    require(exported["scenarios"][0]["scenarioId"] == "suite-scenario"
                && exported["scenarios"][0]["status"] == "passed"
                && exported["scenarios"][0]["coverage"]["observedTransitionCount"] == 1,
            "validation report contains per-scenario status and coverage");
    require(!application.exportScenarioValidationSuiteReport({}).succeeded(),
            "validation report export rejects an empty path");

    const auto ciHistoryPath = directory.path() / "scenario-ci-history.json";
    const auto ciFinalSummaryPath = directory.path() / "scenario-ci-final.json";
    auto ciRun = application.runScenarioValidationCi(
        "ci-build-1", reportPath, ciHistoryPath, ciFinalSummaryPath);
    require(ciRun.completed() && ciRun.ciPassed(),
            "unified CI run completes and passes a clean baseline");
    require(ciRun.validation.scenarios.size() == 1
                && ciRun.validation.passedCount == 1
                && ciRun.summary.revision == "ci-build-1"
                && ciRun.summary.status == ScenarioValidationCiStatus::Passed,
            "unified CI result returns validation and summary from one run");
    ScenarioValidationHistory persistedCiHistory;
    require(ScenarioValidationHistoryFileStorage{}.read(
                ciHistoryPath, persistedCiHistory).succeeded()
                && persistedCiHistory.lastRevision() == "ci-build-1",
            "unified CI run persists regression history");
    nlohmann::json ciArtifact;
    {
        std::ifstream input(ciFinalSummaryPath);
        require(static_cast<bool>(input), "open unified CI summary artifact");
        input >> ciArtifact;
    }
    require(ciArtifact["revision"] == "ci-build-1"
                && ciArtifact["status"] == "passed",
            "unified CI run writes final summary artifact");

    ciRun = application.runScenarioValidationCi(
        "ci-build-2", reportPath, ciHistoryPath, ciFinalSummaryPath);
    require(ciRun.completed() && ciRun.ciPassed()
                && ciRun.summary.revision == "ci-build-2",
            "unified CI run loads and advances existing history");
    const auto rejectedCiRun = application.runScenarioValidationCi(
        "ci-build-2", reportPath, ciHistoryPath, ciFinalSummaryPath);
    ScenarioValidationHistory afterDuplicate;
    require(rejectedCiRun.status == ScenarioValidationCiRunStatus::HistoryUpdateFailed
                && ScenarioValidationHistoryFileStorage{}.read(
                    ciHistoryPath, afterDuplicate).succeeded()
                && afterDuplicate.lastRevision() == "ci-build-2",
            "unified CI run rejects duplicate revision without replacing history");
    const auto missingBaselinePath = directory.path() / "missing-baseline.json";
    const auto badBaselineRun = application.runScenarioValidationCi(
        "ci-build-3", missingBaselinePath, ciHistoryPath, ciFinalSummaryPath);
    require(badBaselineRun.status == ScenarioValidationCiRunStatus::BaselineLoadFailed,
            "unified CI run rejects missing baseline before validation");
    const auto corruptHistoryPath = directory.path() / "corrupt-ci-history.json";
    std::ofstream(corruptHistoryPath) << "{not-json";
    const auto badHistoryRun = application.runScenarioValidationCi(
        "ci-build-3", reportPath, corruptHistoryPath, ciFinalSummaryPath);
    require(badHistoryRun.status == ScenarioValidationCiRunStatus::HistoryLoadFailed,
            "unified CI run rejects corrupt history before validation");
    const auto failedSummaryRun = application.runScenarioValidationCi(
        "ci-build-3", reportPath, ciHistoryPath, {});
    require(failedSummaryRun.status == ScenarioValidationCiRunStatus::InvalidRequest,
            "unified CI run validates all output paths before modifying history");

    const auto summaryWriteFailure = application.runScenarioValidationCi(
        "ci-build-3", reportPath, ciHistoryPath, directory.path());
    require(summaryWriteFailure.status == ScenarioValidationCiRunStatus::SummaryWriteFailed
                && summaryWriteFailure.historyFile.succeeded()
                && application.scenarioValidationHistory().lastRevision() == "ci-build-3",
            "history remains committed and aligned when summary export fails");

    ScenarioValidationSuiteReport loadedBaseline;
    const auto baselineLoad =
        application.loadScenarioValidationSuiteReport(reportPath, loadedBaseline);
    require(baselineLoad.succeeded()
                && loadedBaseline.scenarios.size() == report.scenarios.size()
                && loadedBaseline.scenarios.front().scenarioId == "suite-scenario"
                && loadedBaseline.scenarios.front().validation.status
                    == ScenarioValidationStatus::Passed
                && loadedBaseline.scenarios.front().validation.trace.size()
                    == report.scenarios.front().validation.trace.size(),
            "validation suite baseline round-trips through JSON");

    const auto unsupportedPath = directory.path() / "unsupported-validation.json";
    std::ofstream(unsupportedPath)
        << R"({"formatVersion": 99, "summary": {}, "scenarios": []})";
    ScenarioValidationSuiteReport unchangedOutput = loadedBaseline;
    const auto unsupportedLoad =
        application.loadScenarioValidationSuiteReport(unsupportedPath, unchangedOutput);
    require(unsupportedLoad.status == ScenarioValidationSuiteFileStatus::UnsupportedVersion
                && unchangedOutput.scenarios.size() == loadedBaseline.scenarios.size(),
            "unsupported baseline version is rejected without changing output");

    const auto malformedPath = directory.path() / "malformed-validation.json";
    std::ofstream(malformedPath) << R"({"formatVersion": 1, "summary": {}, "scenarios": [)";
    const auto malformedLoad =
        application.loadScenarioValidationSuiteReport(malformedPath, unchangedOutput);
    require(malformedLoad.status == ScenarioValidationSuiteFileStatus::InvalidDocument
                && unchangedOutput.scenarios.size() == loadedBaseline.scenarios.size(),
            "malformed baseline JSON is rejected atomically");

    const auto ciRegressionPath = directory.path() / "ci-regression.json";
    const auto ciRegression =
        application.exportScenarioValidationRegressionAgainstBaseline(
            ciRegressionPath, reportPath);
    require(ciRegression.succeeded(),
            "CI workflow loads baseline and exports current regression comparison");
    nlohmann::json ciRegressionJson;
    {
        std::ifstream input(ciRegressionPath);
        require(static_cast<bool>(input), "open CI regression report");
        input >> ciRegressionJson;
    }
    require(ciRegressionJson["formatVersion"] == 1
                && ciRegressionJson["hasRegressions"] == false,
            "unchanged baseline produces a clean CI regression report");

    require(!application.exportScenarioValidationRegressionAgainstBaseline(
                ciRegressionPath, malformedPath).succeeded(),
            "CI workflow refuses a malformed baseline");

    auto regressed = report;
    regressed.scenarios.front().validation.status =
        ScenarioValidationStatus::RuntimeFailed;
    regressed.scenarios.front().validation.coverage.transitionCoveragePercent = 0.0;
    regressed.scenarios.front().validation.coverage.observedTransitionCount = 0;
    for (auto& transition : regressed.scenarios.front().validation.coverage.transitions)
        transition.executionCount = 0;

    const auto regression = application.compareScenarioValidationReports(report, regressed);
    require(regression.hasRegressions(),
            "regression analyzer detects validation and coverage regressions");

    require(application.recordScenarioValidationRegressionRevision(
                "test-build-1", report, regressed),
            "application records a regression revision");
    require(application.scenarioValidationHistory().activeIssueCount() > 0,
            "application exposes active regression history");
    require(application.recordScenarioValidationRegressionRevision(
                "test-build-2", regressed, report),
            "application records a resolution revision");
    require(application.scenarioValidationHistory().activeIssueCount() == 0,
            "application marks regressions resolved after recovery");
    require(application.recordScenarioValidationRegressionRevision(
                "test-build-3", report, regressed),
            "application records a regression recurrence");
    require(application.scenarioValidationHistory().activeIssueCount() > 0,
            "application recognizes recurring regressions");

    const auto ciSummaryPath = directory.path() / "scenario-ci-summary.json";
    const auto ciSummaryExport =
        application.exportScenarioValidationCiSummary(ciSummaryPath);
    require(ciSummaryExport.succeeded(),
            "application exports integrated CI validation summary");
    nlohmann::json ciSummaryJson;
    {
        std::ifstream input(ciSummaryPath);
        require(static_cast<bool>(input), "open exported CI summary");
        input >> ciSummaryJson;
    }
    require(ciSummaryJson["formatVersion"] == 1
                && ciSummaryJson["revision"] == "test-build-3"
                && ciSummaryJson["status"] == "failed"
                && ciSummaryJson["regressions"]["reappeared"].size() > 0
                && ciSummaryJson["regressions"]["active"].size() > 0,
            "CI summary combines current validation with regression lifecycle");
    require(std::any_of(regression.regressions.begin(), regression.regressions.end(),
                [](const auto& item) {
                    return item.kind == ScenarioValidationRegressionKind::StatusWorsened;
                }),
            "regression report identifies worsened validation status");
    require(std::any_of(regression.regressions.begin(), regression.regressions.end(),
                [](const auto& item) {
                    return item.kind == ScenarioValidationRegressionKind::TransitionNoLongerObserved;
                }),
            "regression report identifies transitions no longer observed");

    const auto regressionPath = directory.path() / "scenario-regression.json";
    const auto regressionExport =
        application.exportScenarioValidationRegressionReport(
            regressionPath, report, regressed);
    require(regressionExport.succeeded(),
            "application exports scenario regression report");
    nlohmann::json regressionJson;
    {
        std::ifstream input(regressionPath);
        require(static_cast<bool>(input), "open exported scenario regression report");
        input >> regressionJson;
    }
    require(regressionJson["formatVersion"] == 1
                && regressionJson["hasRegressions"] == true
                && regressionJson["changeCount"].get<std::size_t>() > 0,
            "regression JSON contains regression summary");
}

int main()
{
    testGameApplicationFullSaveLoadCycle();
    testFailedApplicationLoadKeepsLiveState();
    testRepeatedSaveLoadAndSlotOverwriteCycles();
    testCorruptSectionsDoNotPartiallyMutateApplicationState();
    testGameApplicationScenarioIntegration();
    testGameApplicationExposesAvailableChoicePresentation();
    testGameApplicationQueuesStartedScenariosAndRetainsBudgetWork();
    testGameApplicationQueuesEventsForWaitingScenarios();
    testGameApplicationQueuesPlayerChoices();
    testGameApplicationLoadsScenarioContentAtomically();
    testGameApplicationRejectsIncompleteScenarioContent();
    testGameApplicationRejectsInvalidScenarioGraph();
    testGameApplicationScenarioReadinessDiagnostics();
    testGameApplicationRunsScenarioValidationSuite();
    std::cout << "All GameApplication persistence tests passed.\n";
    return 0;
}
