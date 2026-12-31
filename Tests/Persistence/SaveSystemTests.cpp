#include "Engine/Persistence/SaveSystem.h"
#include "Engine/Persistence/WorldSaveSerializer.h"
#include "Engine/Persistence/TimeSaveSerializer.h"
#include "Engine/Persistence/CharactersSaveSerializer.h"
#include "Engine/Persistence/CharacterRelationshipsSaveSerializer.h"
#include "Engine/Persistence/ScenarioSaveSerializer.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

class TemporaryDirectory final
{
public:
    TemporaryDirectory()
    {
        static std::atomic_uint64_t counter{0};
        const auto timestamp = std::chrono::steady_clock::now()
                                   .time_since_epoch().count();
        m_path = std::filesystem::temp_directory_path()
            / ("province-engine-save-system-"
               + std::to_string(timestamp) + "-"
               + std::to_string(counter.fetch_add(1)));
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

class Fixture final
{
public:
    Fixture()
        : system(manager, codec, storage)
    {
        require(manager.registerSerializer(std::make_unique<WorldSaveSerializer>()).succeeded(), "register world");
        require(manager.registerSerializer(std::make_unique<TimeSaveSerializer>()).succeeded(), "register time");
        require(manager.registerSerializer(std::make_unique<CharactersSaveSerializer>()).succeeded(), "register characters");
        require(manager.registerSerializer(std::make_unique<CharacterRelationshipsSaveSerializer>()).succeeded(), "register relationships");
        require(manager.registerSerializer(std::make_unique<ScenarioSaveSerializer>()).succeeded(), "register scenarios");
        require(manager.finalizeRegistration().succeeded(), "finalize registry");
    }
    SaveManager manager;
    SaveDocumentCodec codec;
    SaveFileStorage storage;
    SaveSystem system;
};

void testSaveAndLoadRoundTrip()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "slot1.sav";
    GameState source;
    source.world.currentLocationId = "beach";
    require(fixture.system.save(path, source).succeeded(), "save pipeline succeeds");

    GameState loaded;
    loaded.world.currentLocationId = "old";
    require(fixture.system.load(path, loaded).succeeded(), "load pipeline succeeds");
    require(loaded.world.currentLocationId == "beach", "world data restored");
    require(loaded.time.dayNumber == 1 && loaded.time.minuteOfDay == 0, "default time values round-trip");
}

void testFullGameStateRoundTrip()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "complete-state.sav";

    GameState source;
    source.world.currentLocationId = "beach";
    source.time.dayNumber = 23;
    source.time.minuteOfDay = 735;

    CharacterData character;
    character.identity.id = "npc-1";
    character.identity.displayName = "Test NPC";
    character.attributes.values = {{"strength", 12}, {"charm", 8}};
    character.needs = {14, 11, 20};
    character.needsProgress = {2, 1};
    character.rest.isSleeping = true;
    character.condition = {91, 77};
    source.characters.byId.emplace(character.identity.id, character);

    CharacterRelationshipData relationship;
    relationship.values = {{"trust", 65}, {"affection", -3}};
    source.characterRelationships.byCharacterId.emplace(
        character.identity.id, relationship);

    require(fixture.system.save(path, source).succeeded(), "save complete GameState");

    GameState loaded;
    require(fixture.system.load(path, loaded).succeeded(), "load complete GameState");
    require(loaded.world.currentLocationId == "beach", "world section restored");
    require(loaded.time.dayNumber == 23 && loaded.time.minuteOfDay == 735,
            "time section restored");

    const auto& restoredCharacter = loaded.characters.byId.at("npc-1");
    require(restoredCharacter.identity.displayName == "Test NPC",
            "character identity restored");
    require(restoredCharacter.attributes.values.at("strength") == 12,
            "character attributes restored");
    require(restoredCharacter.needs.food == 14
            && restoredCharacter.needs.water == 11
            && restoredCharacter.needs.energy == 20,
            "character needs restored");
    require(restoredCharacter.needsProgress.hungryTime == 2
            && restoredCharacter.needsProgress.noSleepTime == 1,
            "character needs progress restored");
    require(restoredCharacter.rest.isSleeping, "character rest state restored");
    require(restoredCharacter.condition.health == 91
            && restoredCharacter.condition.mood == 77,
            "character condition restored");

    const auto& restoredRelationship =
        loaded.characterRelationships.byCharacterId.at("npc-1");
    require(restoredRelationship.values.at("trust") == 65
            && restoredRelationship.values.at("affection") == -3,
            "NPC-to-player relationship metrics restored");
}

void testScenarioStateRoundTripThroughFileStorage()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "scenario-state.sav";

    GameState source;
    source.scenarios.globalVariables.set("score", 18.0);
    source.scenarios.globalVariables.set("player$", std::string("Alex"));

    ScenarioInstanceState instance;
    instance.instanceId = "active-1";
    instance.scenarioId = "main";
    instance.scenarioVersion = 2;
    instance.variables.set("stage", 4.0);
    instance.waitState = GameTimeWait{3500, "resume_after_time"};

    VariableStore arguments;
    arguments.set("npc$", std::string("anna"));
    VariableStore locals;
    locals.set("temporary", 99.0);
    require(instance.execution.push(ScriptFrame(
        "main", "start", "", std::move(arguments), std::move(locals))),
        "push root scenario frame");
    require(instance.execution.push(ScriptFrame(
        "dialogue", "question", "resume_main")),
        "push nested scenario frame");
    source.scenarios.instances.push_back(std::move(instance));

    require(fixture.system.save(path, source).succeeded(),
            "save active scenario state");

    GameState restored;
    require(fixture.system.load(path, restored).succeeded(),
            "load active scenario state");

    require(std::get<double>(*restored.scenarios.globalVariables.find("score")) == 18.0,
            "restore global numeric variable");
    require(std::get<std::string>(*restored.scenarios.globalVariables.find("player$")) == "Alex",
            "restore global string variable");
    require(restored.scenarios.instances.size() == 1,
            "restore active scenario instance");
    const auto& restoredInstance = restored.scenarios.instances.front();
    require(restoredInstance.instanceId == "active-1",
            "restore scenario instance ID");
    require(restoredInstance.scenarioVersion == 2,
            "restore scenario version");
    require(restoredInstance.execution.depth() == 2,
            "restore nested execution stack");
    require(restoredInstance.execution.current()->scenarioId() == "dialogue",
            "restore current nested scenario");
    require(std::holds_alternative<GameTimeWait>(restoredInstance.waitState),
            "restore game-time wait state");
    require(std::get<GameTimeWait>(restoredInstance.waitState).targetGameMinute == 3500,
            "restore game-time target");
    require(std::get<GameTimeWait>(restoredInstance.waitState).resumePointId == "resume_after_time",
            "restore game-time continuation");
    require(restoredInstance.execution.frames().front().returnPointId().empty(),
            "restore root frame continuation");
    require(std::get<double>(*restoredInstance.execution.frames().front().locals().find("temporary")) == 99.0,
            "restore frame-local variable");
    require(std::get<std::string>(*restoredInstance.execution.frames().front().arguments().find("npc$")) == "anna",
            "restore frame argument");
}

void testMetadataRoundTrip()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "metadata.sav";
    GameState source;
    source.world.currentLocationId = "beach";

    SaveMetadata metadata;
    metadata.title = "Начало второго дня";
    metadata.gameVersion = "0.1.0";
    metadata.createdAt = 1798700000;
    metadata.updatedAt = 1798703600;
    require(fixture.system.save(path, source, metadata).succeeded(), "save with metadata");

    SaveMetadata restoredMetadata;
    bool found = false;
    require(fixture.system.readMetadata(path, restoredMetadata, found).succeeded(), "read metadata");
    require(found, "metadata is present");
    require(restoredMetadata.title == metadata.title, "title round-trips");
    require(restoredMetadata.gameVersion == "0.1.0", "game version round-trips");
    require(restoredMetadata.createdAt == metadata.createdAt
            && restoredMetadata.updatedAt == metadata.updatedAt, "timestamps round-trip");

    GameState loaded;
    SaveMetadata loadedMetadata;
    require(fixture.system.load(path, loaded, &loadedMetadata).succeeded(), "load state and metadata");
    require(loaded.world.currentLocationId == "beach", "state loaded with metadata");
    require(loadedMetadata.title == metadata.title, "load returns metadata");
}

void testLegacySaveHasNoMetadata()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "legacy.sav";
    GameState source;
    source.world.currentLocationId = "old-location";
    require(fixture.system.save(path, source).succeeded(), "write legacy save");

    SaveMetadata metadata;
    bool found = true;
    require(fixture.system.readMetadata(path, metadata, found).succeeded(), "read legacy metadata");
    require(!found, "legacy document reports missing metadata");
    require(metadata.title.empty(), "missing metadata does not modify output");

    GameState loaded;
    require(fixture.system.load(path, loaded).succeeded(), "legacy save remains loadable");
    require(loaded.world.currentLocationId == "old-location", "legacy state restored");
}

void testInvalidMetadataDoesNotMutateOutputs()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "invalid-metadata.sav";
    std::ofstream output(path);
    output << R"({"formatVersion":1,"metadata":{"metadataVersion":99},"sections":{}})";
    output.close();

    SaveMetadata metadata;
    metadata.title = "keep";
    bool found = false;
    const auto result = fixture.system.readMetadata(path, metadata, found);
    require(!result.succeeded(), "unsupported metadata version rejected");
    require(metadata.title == "keep" && !found, "metadata outputs unchanged on failure");
}

void testMissingFilePreservesLiveState()
{
    TemporaryDirectory directory;
    Fixture fixture;
    GameState live;
    live.world.currentLocationId = "keep";
    const auto result = fixture.system.load(directory.path() / "missing.sav", live);
    require(!result.succeeded(), "missing save fails to load");
    require(result.errors().front().code == SaveErrorCode::FileReadFailed, "file read error propagated");
    require(live.world.currentLocationId == "keep", "live state unchanged after read failure");
}

void testMalformedJsonPreservesLiveState()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "broken.sav";
    std::ofstream(path, std::ios::binary) << "{ invalid json";
    GameState live;
    live.world.currentLocationId = "keep";
    const auto result = fixture.system.load(path, live);
    require(!result.succeeded(), "malformed JSON rejected");
    require(result.errors().front().code == SaveErrorCode::JsonParseFailed, "JSON parse error propagated");
    require(live.world.currentLocationId == "keep", "live state unchanged after parse failure");
}

void testInvalidStateDoesNotOverwriteExistingSave()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "slot.sav";
    GameState valid;
    valid.world.currentLocationId = "original";
    require(fixture.system.save(path, valid).succeeded(), "initial save succeeds");

    GameState invalid;
    invalid.time.dayNumber = 0;
    const auto result = fixture.system.save(path, invalid);
    require(!result.succeeded(), "invalid state cannot be saved");
    require(result.errors().front().code == SaveErrorCode::IntegrityValidationFailed, "integrity error propagated");

    GameState loaded;
    require(fixture.system.load(path, loaded).succeeded(), "previous save remains readable");
    require(loaded.world.currentLocationId == "original", "previous save was not overwritten");
}
}

int main()
{
    testSaveAndLoadRoundTrip();
    testFullGameStateRoundTrip();
    testScenarioStateRoundTripThroughFileStorage();
    testMetadataRoundTrip();
    testLegacySaveHasNoMetadata();
    testInvalidMetadataDoesNotMutateOutputs();
    testMissingFilePreservesLiveState();
    testMalformedJsonPreservesLiveState();
    testInvalidStateDoesNotOverwriteExistingSave();
    std::cout << "All SaveSystem tests passed.\n";
    return 0;
}
