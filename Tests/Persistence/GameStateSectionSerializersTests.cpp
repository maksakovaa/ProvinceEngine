#include "Engine/Persistence/TimeSaveSerializer.h"
#include "Engine/Persistence/WorldSaveSerializer.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <iostream>
#include <limits>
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

void testMetadata()
{
    const WorldSaveSerializer world;
    const TimeSaveSerializer time;

    require(world.sectionId() == "world", "world section ID");
    require(world.schemaVersion() == 1, "world schema version");
    require(world.required(), "world section required");
    require(time.sectionId() == "time", "time section ID");
    require(time.schemaVersion() == 1, "time schema version");
    require(time.required(), "time section required");
}

void testWorldRoundTripAndEmptyLocation()
{
    const WorldSaveSerializer serializer;
    GameState source;
    source.world.currentLocationId = "beach";
    source.activeCharacterId = "player";

    SaveValue value;
    SaveError error;
    require(serializer.serialize(source, value, error), "world serialize");
    require(value.at("currentLocationId") == "beach", "world payload");
    require(value.at("activeCharacterId") == "player", "active character payload");

    GameState restored;
    restored.world.currentLocationId = "old";
    restored.activeCharacterId = "old-player";
    require(serializer.deserialize(value, restored, error), "world deserialize");
    require(restored.world.currentLocationId == "beach", "world restored");
    require(restored.activeCharacterId == "player", "active character restored");

    source.world.currentLocationId.clear();
    source.activeCharacterId.clear();
    require(serializer.serialize(source, value, error), "empty location serializes");
    require(serializer.deserialize(value, restored, error), "empty location deserializes");
    require(restored.world.currentLocationId.empty(), "empty location preserved");
    require(restored.activeCharacterId.empty(), "empty active selection preserved");
}

void testWorldInvalidPayloadDoesNotMutateState()
{
    const WorldSaveSerializer serializer;
    GameState state;
    state.world.currentLocationId = "keep";
    state.activeCharacterId = "keep-player";
    SaveError error;

    for (const SaveValue invalid : {
             SaveValue::object(),
             SaveValue{{"currentLocationId", 42}},
             SaveValue{{"currentLocationId", nullptr}}
         })
    {
        require(!serializer.deserialize(invalid, state, error),
                "invalid world payload rejected");
        require(state.world.currentLocationId == "keep",
                "world unchanged after invalid payload");
        require(state.activeCharacterId == "keep-player",
                "active character unchanged after invalid payload");
        require(error.code == SaveErrorCode::SectionDeserializationFailed,
                "world error reported");
    }
}

void testTimeRoundTripAndBoundaries()
{
    const TimeSaveSerializer serializer;
    GameState source;
    source.time.dayNumber = 1;
    source.time.minuteOfDay = 1439;

    SaveValue value;
    SaveError error;
    require(serializer.serialize(source, value, error), "time serialize");
    require(value.at("dayNumber") == 1, "day number serialized");
    require(value.at("minuteOfDay") == 1439, "minute serialized");

    GameState restored;
    restored.time.dayNumber = 8;
    restored.time.minuteOfDay = 8;
    require(serializer.deserialize(value, restored, error), "time deserialize");
    require(restored.time.dayNumber == 1, "day number restored");
    require(restored.time.minuteOfDay == 1439, "minute restored");
}

void testTimeInvalidPayloadDoesNotMutateState()
{
    const TimeSaveSerializer serializer;
    GameState state;
    state.time.dayNumber = 7;
    state.time.minuteOfDay = 600;
    SaveError error;

    const SaveValue invalidValues[] = {
        SaveValue::object(),
        SaveValue{{"dayNumber", 0}, {"minuteOfDay", 0}},
        SaveValue{{"dayNumber", 1}, {"minuteOfDay", -1}},
        SaveValue{{"dayNumber", 1}, {"minuteOfDay", 1440}},
        SaveValue{{"dayNumber", 1.5}, {"minuteOfDay", 10}},
        SaveValue{{"dayNumber", std::numeric_limits<std::uint64_t>::max()},
                  {"minuteOfDay", 10}}
    };

    for (const auto& invalid : invalidValues)
    {
        require(!serializer.deserialize(invalid, state, error),
                "invalid time payload rejected");
        require(state.time.dayNumber == 7 && state.time.minuteOfDay == 600,
                "time unchanged after invalid payload");
        require(error.code == SaveErrorCode::SectionDeserializationFailed,
                "time error reported");
    }
}

void testSerializersDoNotTouchOtherSections()
{
    const WorldSaveSerializer world;
    const TimeSaveSerializer time;
    GameState state;
    state.time.dayNumber = 9;
    state.world.currentLocationId = "before";

    SaveError error;
    require(world.deserialize(
        SaveValue{{"currentLocationId", "after"}}, state, error),
        "world deserialize succeeds");
    require(state.activeCharacterId.empty(),
            "legacy world payload clears active selection");
    require(state.time.dayNumber == 9, "world serializer leaves time unchanged");

    require(time.deserialize(
        SaveValue{{"dayNumber", 3}, {"minuteOfDay", 30}}, state, error),
        "time deserialize succeeds");
    require(state.world.currentLocationId == "after",
            "time serializer leaves world unchanged");
}
}

int main()
{
    testMetadata();
    testWorldRoundTripAndEmptyLocation();
    testWorldInvalidPayloadDoesNotMutateState();
    testTimeRoundTripAndBoundaries();
    testTimeInvalidPayloadDoesNotMutateState();
    testSerializersDoNotTouchOtherSections();

    std::cout << "All GameState section serializer tests passed.\\n";
    return 0;
}
