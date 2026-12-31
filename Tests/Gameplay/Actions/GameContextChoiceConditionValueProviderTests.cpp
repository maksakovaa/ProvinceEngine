#include "Engine/Gameplay/Actions/GameContextChoiceConditionValueProvider.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <unordered_map>

namespace
{
void require(bool value, const char* message)
{
    if (!value)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

class TestWorld final : public IWorld
{
public:
    std::string_view currentLocationId() const noexcept override { return "room"; }
    bool setCurrentLocationId(std::string_view) override { return false; }
};

class TestTime final : public IGameTime
{
public:
    int dayNumber() const noexcept override { return 4; }
    int minuteOfDay() const noexcept override { return 615; }
    bool advanceMinutes(int, CharacterData&) override { return false; }
};

class TestCharacters final : public ICharacters
{
public:
    CharacterData* find(std::string_view id) override
    {
        const auto it = values.find(std::string(id));
        return it == values.end() ? nullptr : &it->second;
    }
    const CharacterData* find(std::string_view id) const override
    {
        const auto it = values.find(std::string(id));
        return it == values.end() ? nullptr : &it->second;
    }
    std::size_t size() const noexcept override { return values.size(); }
    std::unordered_map<std::string, CharacterData> values;
};

class TestManagement final : public ICharacterManagement
{
public:
    bool registerCharacter(CharacterData) override { return false; }
    bool removeCharacter(std::string_view) override { return false; }
};

class TestNeeds final : public ICharacterNeedsSystem
{
public:
    bool changeFood(std::string_view, int) override { return false; }
    bool changeWater(std::string_view, int) override { return false; }
    bool changeEnergy(std::string_view, int) override { return false; }
};

class TestRelationships final : public ICharacterRelationshipsSystem
{
public:
    RelationshipValueResult getValue(
        std::string_view characterId, std::string_view valueId) const override
    {
        if (characterId == "npc-1" && valueId == "trust")
            return {RelationshipOperationResult::Success, 37};
        return {RelationshipOperationResult::ValueNotFound, 0};
    }
    bool hasValue(std::string_view, std::string_view) const override { return false; }
    RelationshipOperationResult setValue(std::string_view, std::string_view, int) override
    { return RelationshipOperationResult::InvalidArgument; }
    RelationshipOperationResult changeValue(std::string_view, std::string_view, int) override
    { return RelationshipOperationResult::InvalidArgument; }
    RelationshipOperationResult removeValue(std::string_view, std::string_view) override
    { return RelationshipOperationResult::InvalidArgument; }
};

class TestRest final : public ICharacterRestSystem
{
public:
    bool sleep(CharacterData&, const SleepRequest&) override { return false; }
    bool wakeUp(CharacterData&, WakeUpMode) override { return false; }
};

void testReadsGameTime()
{
    TestWorld world;
    TestTime time;
    TestCharacters characters;
    TestManagement management;
    TestNeeds needs;
    TestRelationships relationships;
    TestRest rest;
    GameContext context(world, time, characters, management, needs, relationships, rest);
    GameContextChoiceConditionValueProvider values(context);
    ChoiceAvailabilityQuery query;

    require(values.readNumber(query, "time/day_number") == 4.0,
            "reads day number");
    require(values.readNumber(query, "time/minute_of_day") == 615.0,
            "reads minute of day");
}

void testReadsCharacterStateAndRelationships()
{
    TestWorld world;
    TestTime time;
    TestCharacters characters;
    TestManagement management;
    TestNeeds needs;
    TestRelationships relationships;
    TestRest rest;

    CharacterData npc;
    npc.identity.id = "npc-1";
    npc.needs.food = 11;
    npc.condition.health = 82;
    npc.rest.isSleeping = true;
    npc.attributes.values["courage"] = 6;
    characters.values.emplace("npc-1", npc);

    GameContext context(world, time, characters, management, needs, relationships, rest);
    GameContextChoiceConditionValueProvider values(context);
    ChoiceAvailabilityQuery query;

    require(values.readNumber(query, "character/npc-1/needs/food") == 11.0,
            "reads character need");
    require(values.readNumber(query, "character/npc-1/condition/health") == 82.0,
            "reads character condition");
    require(values.readNumber(query, "character/npc-1/attributes/courage") == 6.0,
            "reads generic character attribute");
    require(values.readNumber(query, "character/npc-1/relationships/trust") == 37.0,
            "reads existing relationship metric");
    require(values.readFlag(query, "character/npc-1/rest/sleeping") == true,
            "reads sleeping flag");
}

void testMissingValuesFailClosed()
{
    TestWorld world;
    TestTime time;
    TestCharacters characters;
    TestManagement management;
    TestNeeds needs;
    TestRelationships relationships;
    TestRest rest;
    GameContext context(world, time, characters, management, needs, relationships, rest);
    GameContextChoiceConditionValueProvider values(context);
    ChoiceAvailabilityQuery query;

    require(!values.readNumber(query, "character/absent/needs/food"),
            "unknown character has no numeric value");
    require(!values.readNumber(query, "character/npc-1/relationships/missing"),
            "missing relationship has no numeric value");
    require(!values.readFlag(query, "character/absent/rest/sleeping"),
            "unknown character has no flag");
}

void testReadsWorldLocationFlag()
{
    TestWorld world;
    TestTime time;
    TestCharacters characters;
    TestManagement management;
    TestNeeds needs;
    TestRelationships relationships;
    TestRest rest;
    GameContext context(world, time, characters, management, needs, relationships, rest);
    GameContextChoiceConditionValueProvider values(context);
    ChoiceAvailabilityQuery query;

    require(values.readFlag(query, "world/location/room") == true,
            "current location flag is true");
    require(values.readFlag(query, "world/location/other") == false,
            "other location flag is false");
}
}

int main()
{
    testReadsGameTime();
    testReadsCharacterStateAndRelationships();
    testMissingValuesFailClosed();
    testReadsWorldLocationFlag();
    std::cout << "All GameContextChoiceConditionValueProvider tests passed.\n";
    return 0;
}
