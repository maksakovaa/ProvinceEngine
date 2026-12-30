#include "Engine/Gameplay/Characters/CharacterCoordinator.h"
#include "Engine/Gameplay/Characters/CharacterRepository.h"

#include <cstdlib>
#include <string>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

CharacterData makeCharacter(const std::string& id)
{
    CharacterData character;
    character.identity.id = id;
    character.identity.displayName = id;
    return character;
}

void testRegistrationCreatesBothRecords()
{
    CharactersState charactersState;
    CharacterRelationshipsState relationshipsState;
    CharacterRepository characters(charactersState);
    CharacterRelationshipsRepository relationships(relationshipsState);
    CharacterCoordinator coordinator(characters, characters, relationships);

    require(coordinator.registerCharacter(makeCharacter("npc_1")));
    require(characters.find("npc_1") != nullptr);
    require(relationships.find("npc_1") != nullptr);
    require(relationships.find("npc_1")->values.empty());
    require(characters.size() == 1);
    require(relationships.size() == 1);
}

void testRegistrationRejectsEmptyAndDuplicateIds()
{
    CharactersState charactersState;
    CharacterRelationshipsState relationshipsState;
    CharacterRepository characters(charactersState);
    CharacterRelationshipsRepository relationships(relationshipsState);
    CharacterCoordinator coordinator(characters, characters, relationships);

    require(!coordinator.registerCharacter(makeCharacter("")));
    require(coordinator.registerCharacter(makeCharacter("npc_1")));
    require(!coordinator.registerCharacter(makeCharacter("npc_1")));
    require(characters.size() == 1);
    require(relationships.size() == 1);
}

void testRegistrationDoesNotAdoptOrphanRelationshipRecord()
{
    CharactersState charactersState;
    CharacterRelationshipsState relationshipsState;
    CharacterRepository characters(charactersState);
    CharacterRelationshipsRepository relationships(relationshipsState);
    CharacterCoordinator coordinator(characters, characters, relationships);

    require(relationships.add("npc_1"));
    relationships.find("npc_1")->values.emplace("trust", 42);

    require(!coordinator.registerCharacter(makeCharacter("npc_1")));
    require(characters.find("npc_1") == nullptr);
    require(relationships.find("npc_1") != nullptr);
    require(relationships.find("npc_1")->values.at("trust") == 42);
}

void testRemovalDeletesBothRecords()
{
    CharactersState charactersState;
    CharacterRelationshipsState relationshipsState;
    CharacterRepository characters(charactersState);
    CharacterRelationshipsRepository relationships(relationshipsState);
    CharacterCoordinator coordinator(characters, characters, relationships);

    require(coordinator.registerCharacter(makeCharacter("npc_1")));
    relationships.find("npc_1")->values.emplace("trust", 42);

    require(coordinator.removeCharacter("npc_1"));
    require(characters.find("npc_1") == nullptr);
    require(relationships.find("npc_1") == nullptr);
    require(characters.size() == 0);
    require(relationships.size() == 0);
}

void testReRegistrationCreatesFreshRelationshipRecord()
{
    CharactersState charactersState;
    CharacterRelationshipsState relationshipsState;
    CharacterRepository characters(charactersState);
    CharacterRelationshipsRepository relationships(relationshipsState);
    CharacterCoordinator coordinator(characters, characters, relationships);

    require(coordinator.registerCharacter(makeCharacter("npc_1")));
    relationships.find("npc_1")->values.emplace("trust", 75);
    require(coordinator.removeCharacter("npc_1"));

    require(coordinator.registerCharacter(makeCharacter("npc_1")));
    require(relationships.find("npc_1") != nullptr);
    require(relationships.find("npc_1")->values.empty());
}

void testRemovalRefusesBrokenInvariantWithoutPartialMutation()
{
    CharactersState charactersState;
    CharacterRelationshipsState relationshipsState;
    CharacterRepository characters(charactersState);
    CharacterRelationshipsRepository relationships(relationshipsState);
    CharacterCoordinator coordinator(characters, characters, relationships);

    require(characters.add(makeCharacter("npc_1")));
    require(!coordinator.removeCharacter("npc_1"));
    require(characters.find("npc_1") != nullptr);
    require(characters.size() == 1);
    require(relationships.size() == 0);
}

void testRemovalOfUnknownCharacterIsHarmless()
{
    CharactersState charactersState;
    CharacterRelationshipsState relationshipsState;
    CharacterRepository characters(charactersState);
    CharacterRelationshipsRepository relationships(relationshipsState);
    CharacterCoordinator coordinator(characters, characters, relationships);

    require(!coordinator.removeCharacter("missing"));
    require(characters.size() == 0);
    require(relationships.size() == 0);
}
}

int main()
{
    testRegistrationCreatesBothRecords();
    testRegistrationRejectsEmptyAndDuplicateIds();
    testRegistrationDoesNotAdoptOrphanRelationshipRecord();
    testRemovalDeletesBothRecords();
    testReRegistrationCreatesFreshRelationshipRecord();
    testRemovalRefusesBrokenInvariantWithoutPartialMutation();
    testRemovalOfUnknownCharacterIsHarmless();
}
