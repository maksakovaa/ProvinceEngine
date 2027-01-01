#include "Engine/Persistence/CharactersSaveSerializer.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <iostream>
#include <limits>
#include <optional>
#include <string>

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

CharacterData makeCharacter(const std::string& id, const std::string& name)
{
    CharacterData character;
    character.identity.id = id;
    character.identity.displayName = name;
    character.attributes.values = {{"strength", 17}, {"charm", -2}};
    character.needs = {13, 9, 21};
    character.needsProgress = {4, 2};
    character.rest.isSleeping = true;
    character.clothing.outfitType = CharacterOutfitType::Skirt;
    character.clothing.underwearWorn = false;
    character.clothing.stockingsWorn = true;
    character.clothing.dirty = true;
    character.clothing.skirtStyle = true;
    character.condition = {87, 63};
    character.activeEffects = {{"inspired", 45, 2}, {"blessing", std::nullopt, 1}};
    return character;
}

void testMetadata()
{
    const CharactersSaveSerializer serializer;
    require(serializer.sectionId() == "characters", "section ID");
    require(serializer.schemaVersion() == 1, "schema version");
    require(serializer.required(), "section required");
}

void testRoundTripAllCharacterFields()
{
    const CharactersSaveSerializer serializer;
    GameState source;
    source.characters.byId.emplace("npc-b", makeCharacter("npc-b", "B"));
    source.characters.byId.emplace("npc-a", makeCharacter("npc-a", "A"));

    SaveValue value;
    SaveError error;
    require(serializer.serialize(source, value, error), "serialize succeeds");
    require(value.is_array() && value.size() == 2, "characters stored as array");
    require(value[0].at("id") == "npc-a", "serialization order is stable");

    GameState restored;
    require(serializer.deserialize(value, restored, error), "deserialize succeeds");
    require(restored.characters.byId.size() == 2, "both characters restored");

    const CharacterData* character = &restored.characters.byId.at("npc-a");
    require(character->identity.id == "npc-a", "identity ID");
    require(character->identity.displayName == "A", "display name");
    require(character->attributes.values.at("strength") == 17, "positive attribute");
    require(character->attributes.values.at("charm") == -2, "negative attribute");
    require(character->needs.food == 13 && character->needs.water == 9
            && character->needs.energy == 21, "needs");
    require(character->needsProgress.hungryTime == 4
            && character->needsProgress.noSleepTime == 2, "needs progress");
    require(character->rest.isSleeping, "rest state");
    require(character->clothing.outfitType == CharacterOutfitType::Skirt
                && !character->clothing.underwearWorn
                && character->clothing.stockingsWorn
                && character->clothing.dirty
                && character->clothing.skirtStyle,
            "clothing state restored");
    require(character->condition.health == 87
            && character->condition.mood == 63, "condition");
    require(character->activeEffects.size() == 2, "active effects restored");
    require(character->activeEffects[0].id == "inspired"
                && character->activeEffects[0].remainingGameMinutes == 45
                && character->activeEffects[0].stacks == 2,
            "timed stacked effect restored");
    require(character->activeEffects[1].id == "blessing"
                && !character->activeEffects[1].remainingGameMinutes,
            "permanent effect restored");
}

void testLegacyPayloadDefaultsEffectsToEmpty()
{
    const CharactersSaveSerializer serializer;
    SaveValue legacy = SaveValue::array({SaveValue{
        {"id", "legacy"}, {"displayName", "Legacy"},
        {"attributes", SaveValue::object()},
        {"needs", {{"food", 1}, {"water", 2}, {"energy", 3}}},
        {"needsProgress", {{"hungryTime", 0}, {"noSleepTime", 0}}},
        {"rest", {{"isSleeping", false}}},
        {"condition", {{"health", 100}, {"mood", 100}}}
    }});

    GameState restored;
    SaveError error;
    require(serializer.deserialize(legacy, restored, error),
            "legacy payload without effects is accepted");
    require(restored.characters.byId.at("legacy").activeEffects.empty(),
            "legacy character starts with no active effects");
    const auto& clothing = restored.characters.byId.at("legacy").clothing;
    require(clothing.outfitType == CharacterOutfitType::None
                && !clothing.underwearWorn && !clothing.stockingsWorn
                && !clothing.dirty && !clothing.skirtStyle,
            "legacy character receives default clothing state");
}

void testEmptyCollectionAndDefaultValues()
{
    const CharactersSaveSerializer serializer;
    GameState source;
    SaveValue value;
    SaveError error;
    require(serializer.serialize(source, value, error), "empty serialize");
    require(value.is_array() && value.empty(), "empty array stored");

    GameState restored;
    restored.characters.byId.emplace("old", makeCharacter("old", "Old"));
    require(serializer.deserialize(value, restored, error), "empty deserialize");
    require(restored.characters.byId.empty(), "old collection replaced by empty");
}

void testInvalidPayloadDoesNotMutateCharacters()
{
    const CharactersSaveSerializer serializer;
    GameState state;
    state.characters.byId.emplace("keep", makeCharacter("keep", "Keep"));
    SaveError error;

    const SaveValue invalidValues[] = {
        SaveValue::object(),
        SaveValue::array({SaveValue::object()}),
        SaveValue::array({SaveValue{{"id", "npc"}}}),
        SaveValue::array({SaveValue{
            {"id", "npc"}, {"displayName", "NPC"},
            {"attributes", SaveValue::object()},
            {"needs", {{"food", 1}, {"water", 2}, {"energy", 3}}},
            {"needsProgress", {{"hungryTime", 0}, {"noSleepTime", 0}}},
            {"rest", {{"isSleeping", "yes"}}},
            {"condition", {{"health", 100}, {"mood", 100}}}
        }}),
        SaveValue::array({SaveValue{
            {"id", "npc"}, {"displayName", "NPC"},
            {"attributes", SaveValue::object()},
            {"needs", {{"food", 1}, {"water", 2}, {"energy", 3}}},
            {"needsProgress", {{"hungryTime", 0}, {"noSleepTime", 0}}},
            {"rest", {{"isSleeping", false}}},
            {"condition", {{"health", 100}, {"mood", 100}}},
            {"clothing", {{"outfitType", "unknown"},
                          {"underwearWorn", false}, {"stockingsWorn", false},
                          {"dirty", false}, {"skirtStyle", false}}}
        }}),
        SaveValue::array({SaveValue{
            {"id", "npc"}, {"displayName", "NPC"},
            {"attributes", {{"strength", 1.5}}},
            {"needs", {{"food", 1}, {"water", 2}, {"energy", 3}}},
            {"needsProgress", {{"hungryTime", 0}, {"noSleepTime", 0}}},
            {"rest", {{"isSleeping", false}}},
            {"condition", {{"health", 100}, {"mood", 100}}}
        }}),
        SaveValue::array({
            SaveValue{{"id", "same"}, {"displayName", "One"},
                      {"attributes", SaveValue::object()},
                      {"needs", {{"food", 1}, {"water", 2}, {"energy", 3}}},
                      {"needsProgress", {{"hungryTime", 0}, {"noSleepTime", 0}}},
                      {"rest", {{"isSleeping", false}}},
                      {"condition", {{"health", 100}, {"mood", 100}}}},
            SaveValue{{"id", "same"}, {"displayName", "Two"},
                      {"attributes", SaveValue::object()},
                      {"needs", {{"food", 1}, {"water", 2}, {"energy", 3}}},
                      {"needsProgress", {{"hungryTime", 0}, {"noSleepTime", 0}}},
                      {"rest", {{"isSleeping", false}}},
                      {"condition", {{"health", 100}, {"mood", 100}}}}
        })
    };

    for (const auto& invalid : invalidValues)
    {
        require(!serializer.deserialize(invalid, state, error),
                "invalid payload rejected");
        require(state.characters.byId.size() == 1
                && state.characters.byId.contains("keep"),
                "characters unchanged after invalid payload");
        require(error.code == SaveErrorCode::SectionDeserializationFailed,
                "deserialization error returned");
        require(error.sectionId == "characters", "error section ID");
    }
}

void testSerializerDoesNotTouchOtherSections()
{
    const CharactersSaveSerializer serializer;
    GameState state;
    state.world.currentLocationId = "home";
    state.time.dayNumber = 12;
    state.characterRelationships.byCharacterId.emplace("npc", CharacterRelationshipData{});

    SaveError error;
    require(serializer.deserialize(SaveValue::array(), state, error),
            "empty character payload accepted");
    require(state.world.currentLocationId == "home", "world unchanged");
    require(state.time.dayNumber == 12, "time unchanged");
    require(state.characterRelationships.byCharacterId.contains("npc"),
            "relationship data unchanged");
}
}

int main()
{
    testMetadata();
    testRoundTripAllCharacterFields();
    testLegacyPayloadDefaultsEffectsToEmpty();
    testEmptyCollectionAndDefaultValues();
    testInvalidPayloadDoesNotMutateCharacters();
    testSerializerDoesNotTouchOtherSections();

    std::cout << "All CharactersSaveSerializer tests passed.\n";
    return 0;
}
