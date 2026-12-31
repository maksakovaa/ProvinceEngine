#include "Engine/Persistence/SaveValue.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <string>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

void testSaveValueSupportsJsonObject()
{
    SaveValue value = {
        {"characterId", "npc_01"},
        {"attributes", {
            {"mood", 75},
            {"trust", 12}
        }}
    };

    require(value.is_object());
    require(value.at("characterId").get<std::string>() == "npc_01");
    require(value.at("attributes").at("mood").get<int>() == 75);
    require(value.at("attributes").at("trust").get<int>() == 12);
}

void testSaveValueSupportsJsonArrayAndNull()
{
    SaveValue value = {
        {"items", SaveValue::array({1, 2, 3})},
        {"optional", nullptr}
    };

    require(value.at("items").is_array());
    require(value.at("items").size() == 3);
    require(value.at("items").at(2).get<int>() == 3);
    require(value.at("optional").is_null());
}

void testSaveValueCanRoundTripJsonText()
{
    const SaveValue original = {
        {"dayNumber", 4},
        {"minuteOfDay", 630},
        {"locationId", "home"}
    };

    const std::string serialized = original.dump();
    const SaveValue restored = SaveValue::parse(serialized);

    require(restored == original);
}
}

int main()
{
    testSaveValueSupportsJsonObject();
    testSaveValueSupportsJsonArrayAndNull();
    testSaveValueCanRoundTripJsonText();
}
