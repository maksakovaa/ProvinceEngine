#include "Game/GameApplication.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\\n';
        std::exit(1);
    }
}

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
}

int main()
{
    testGameApplicationFullSaveLoadCycle();
    testFailedApplicationLoadKeepsLiveState();
    std::cout << "All GameApplication persistence tests passed.\\n";
    return 0;
}
