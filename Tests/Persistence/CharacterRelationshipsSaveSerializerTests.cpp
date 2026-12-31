#include "Engine/Persistence/CharacterRelationshipsSaveSerializer.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <iostream>
#include <limits>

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

void testMetadata()
{
    const CharacterRelationshipsSaveSerializer serializer;
    require(serializer.sectionId() == "characterRelationships", "section ID");
    require(serializer.schemaVersion() == 1, "schema version");
    require(serializer.required(), "section required");
}

void testRoundTripNpcToPlayerMetrics()
{
    const CharacterRelationshipsSaveSerializer serializer;
    GameState source;

    CharacterRelationshipData first;
    first.values = {{"trust", 72}, {"affection", -5}};
    source.characterRelationships.byCharacterId.emplace("npc-a", first);

    CharacterRelationshipData second;
    second.values = {{"custom_metric_42", 0}};
    source.characterRelationships.byCharacterId.emplace("npc-b", second);

    SaveValue value;
    SaveError error;
    require(serializer.serialize(source, value, error), "serialize succeeds");
    require(value.is_object(), "top-level object");
    require(value.at("npc-a").at("trust") == 72, "trust stored");
    require(value.at("npc-a").at("affection") == -5, "negative metric stored");
    require(value.at("npc-b").at("custom_metric_42") == 0,
            "arbitrary metric ID stored");

    GameState restored;
    require(serializer.deserialize(value, restored, error), "deserialize succeeds");
    require(restored.characterRelationships.byCharacterId.size() == 2,
            "both relationship records restored");
    require(restored.characterRelationships.byCharacterId.at("npc-a")
                .values.at("trust") == 72,
            "trust restored");
    require(restored.characterRelationships.byCharacterId.at("npc-a")
                .values.at("affection") == -5,
            "negative metric restored");
    require(restored.characterRelationships.byCharacterId.at("npc-b")
                .values.at("custom_metric_42") == 0,
            "arbitrary metric restored");
}

void testEmptyRecordsAndEmptyCollection()
{
    const CharacterRelationshipsSaveSerializer serializer;
    GameState source;
    source.characterRelationships.byCharacterId.emplace(
        "npc-without-metrics", CharacterRelationshipData{});

    SaveValue value;
    SaveError error;
    require(serializer.serialize(source, value, error), "empty metrics serialize");
    require(value.at("npc-without-metrics").is_object()
            && value.at("npc-without-metrics").empty(),
            "empty relationship record retained");

    GameState restored;
    require(serializer.deserialize(value, restored, error), "empty metrics deserialize");
    require(restored.characterRelationships.byCharacterId.contains(
                "npc-without-metrics"),
            "empty relationship record restored");
    require(restored.characterRelationships.byCharacterId.at(
                "npc-without-metrics").values.empty(),
            "relationship record has no implicit metrics");

    require(serializer.deserialize(SaveValue::object(), restored, error),
            "empty collection deserialize");
    require(restored.characterRelationships.byCharacterId.empty(),
            "empty collection replaces previous data");
}

void testInvalidPayloadDoesNotMutateState()
{
    const CharacterRelationshipsSaveSerializer serializer;
    GameState state;
    CharacterRelationshipData keep;
    keep.values.emplace("trust", 10);
    state.characterRelationships.byCharacterId.emplace("keep", keep);

    const SaveValue invalidValues[] = {
        SaveValue::array(),
        SaveValue{{"npc-a", 5}},
        SaveValue{{"npc-a", SaveValue::array()}},
        SaveValue{{"npc-a", {{"trust", 1.5}}}},
        SaveValue{{"npc-a", {{"trust", "high"}}}},
        SaveValue{{"npc-a", {{"trust",
            std::numeric_limits<std::uint64_t>::max()}}}}
    };

    SaveError error;
    for (const auto& invalid : invalidValues)
    {
        require(!serializer.deserialize(invalid, state, error),
                "invalid payload rejected");
        require(state.characterRelationships.byCharacterId.size() == 1
                && state.characterRelationships.byCharacterId.contains("keep"),
                "relationship state unchanged");
        require(state.characterRelationships.byCharacterId.at("keep")
                    .values.at("trust") == 10,
                "existing metric unchanged");
        require(error.code == SaveErrorCode::SectionDeserializationFailed,
                "deserialization error returned");
        require(error.sectionId == "characterRelationships",
                "error section ID");
    }
}

void testSerializerDoesNotTouchOtherSections()
{
    const CharacterRelationshipsSaveSerializer serializer;
    GameState state;
    state.world.currentLocationId = "home";
    state.time.dayNumber = 11;
    state.characters.byId.emplace("npc", CharacterData{});

    SaveError error;
    require(serializer.deserialize(
        SaveValue{{"npc", {{"trust", 30}}}}, state, error),
        "relationship deserialize succeeds");
    require(state.world.currentLocationId == "home", "world unchanged");
    require(state.time.dayNumber == 11, "time unchanged");
    require(state.characters.byId.contains("npc"), "characters unchanged");
}
}

int main()
{
    testMetadata();
    testRoundTripNpcToPlayerMetrics();
    testEmptyRecordsAndEmptyCollection();
    testInvalidPayloadDoesNotMutateState();
    testSerializerDoesNotTouchOtherSections();

    std::cout << "All CharacterRelationshipsSaveSerializer tests passed.\n";
    return 0;
}
