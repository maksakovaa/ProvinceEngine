#include "Engine/Persistence/SaveSystem.h"
#include "Engine/Persistence/WorldSaveSerializer.h"
#include "Engine/Persistence/TimeSaveSerializer.h"
#include "Engine/Persistence/CharactersSaveSerializer.h"
#include "Engine/Persistence/CharacterRelationshipsSaveSerializer.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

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
                                   .time_since_epoch()
                                   .count();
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
        require(manager.registerSerializer(
                    std::make_unique<WorldSaveSerializer>()).succeeded(),
                "register world serializer");
        require(manager.registerSerializer(
                    std::make_unique<TimeSaveSerializer>()).succeeded(),
                "register time serializer");
        require(manager.registerSerializer(
                    std::make_unique<CharactersSaveSerializer>()).succeeded(),
                "register characters serializer");
        require(manager.registerSerializer(
                    std::make_unique<CharacterRelationshipsSaveSerializer>()).succeeded(),
                "register relationships serializer");
        require(manager.finalizeRegistration().succeeded(),
                "finalize serializer registry");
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

    require(fixture.system.save(path, source).succeeded(),
            "save pipeline succeeds");

    GameState loaded;
    loaded.world.currentLocationId = "old";
    require(fixture.system.load(path, loaded).succeeded(),
            "load pipeline succeeds");
    require(loaded.world.currentLocationId == "beach",
            "world data restored");
    require(loaded.time.dayNumber == 1 && loaded.time.minuteOfDay == 0,
            "unregistered time section remains default-initialized");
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

    require(fixture.system.save(path, source).succeeded(),
            "complete GameState save succeeds");

    GameState loaded;
    loaded.world.currentLocationId = "old";
    require(fixture.system.load(path, loaded).succeeded(),
            "complete GameState load succeeds");

    require(loaded.world.currentLocationId == "beach",
            "world section restored");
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
    require(restoredCharacter.rest.isSleeping,
            "character rest state restored");
    require(restoredCharacter.condition.health == 91
            && restoredCharacter.condition.mood == 77,
            "character condition restored");

    const auto& restoredRelationship =
        loaded.characterRelationships.byCharacterId.at("npc-1");
    require(restoredRelationship.values.at("trust") == 65
            && restoredRelationship.values.at("affection") == -3,
            "NPC-to-player relationship metrics restored");
}

void testMissingFilePreservesLiveState()
{
    TemporaryDirectory directory;
    Fixture fixture;
    GameState live;
    live.world.currentLocationId = "keep";

    const auto result = fixture.system.load(
        directory.path() / "missing.sav", live);
    require(!result.succeeded(), "missing save fails to load");
    require(result.errors().front().code == SaveErrorCode::FileReadFailed,
            "file read error propagated");
    require(live.world.currentLocationId == "keep",
            "live state unchanged after read failure");
}

void testMalformedJsonPreservesLiveState()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "broken.sav";

    {
        std::ofstream output(path, std::ios::binary);
        output << "{ invalid json";
    }

    GameState live;
    live.world.currentLocationId = "keep";
    const auto result = fixture.system.load(path, live);

    require(!result.succeeded(), "malformed JSON rejected");
    require(result.errors().front().code == SaveErrorCode::JsonParseFailed,
            "JSON parse error propagated");
    require(live.world.currentLocationId == "keep",
            "live state unchanged after parse failure");
}

void testInvalidStateDoesNotOverwriteExistingSave()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "slot.sav";

    GameState valid;
    valid.world.currentLocationId = "original";
    require(fixture.system.save(path, valid).succeeded(),
            "initial save succeeds");

    GameState invalid;
    invalid.time.dayNumber = 0;
    const auto result = fixture.system.save(path, invalid);

    require(!result.succeeded(), "invalid state cannot be saved");
    require(result.errors().front().code == SaveErrorCode::IntegrityValidationFailed,
            "integrity error propagated");

    GameState loaded;
    require(fixture.system.load(path, loaded).succeeded(),
            "previous save remains readable");
    require(loaded.world.currentLocationId == "original",
            "previous save was not overwritten");
}
}

int main()
{
    testSaveAndLoadRoundTrip();
    testFullGameStateRoundTrip();
    testMissingFilePreservesLiveState();
    testMalformedJsonPreservesLiveState();
    testInvalidStateDoesNotOverwriteExistingSave();

    std::cout << "All SaveSystem tests passed.\n";
    return 0;
}
