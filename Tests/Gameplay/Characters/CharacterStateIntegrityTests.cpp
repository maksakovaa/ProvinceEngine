#include "Engine/Gameplay/Characters/CharacterStateIntegrityValidator.h"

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

bool containsIssue(
    const std::vector<CharacterStateIntegrityIssue>& issues,
    CharacterStateIntegrityIssueType type,
    const std::string& characterId = {},
    const std::string& valueId = {})
{
    for (const auto& issue : issues)
    {
        if (issue.type == type
            && issue.characterId == characterId
            && issue.valueId == valueId)
        {
            return true;
        }
    }

    return false;
}

void testConsistentStateHasNoIssues()
{
    CharactersState characters;
    CharacterRelationshipsState relationships;

    characters.byId.emplace("npc_1", makeCharacter("npc_1"));
    relationships.byCharacterId.emplace("npc_1", CharacterRelationshipData{});
    relationships.byCharacterId.at("npc_1").values.emplace("trust", 10);

    const CharacterStateIntegrityValidator validator;
    require(validator.validate(characters, relationships).empty());
}

void testMissingRelationshipRecordIsDetected()
{
    CharactersState characters;
    CharacterRelationshipsState relationships;

    characters.byId.emplace("npc_1", makeCharacter("npc_1"));

    const CharacterStateIntegrityValidator validator;
    const auto issues = validator.validate(characters, relationships);

    require(issues.size() == 1);
    require(containsIssue(
        issues,
        CharacterStateIntegrityIssueType::MissingRelationshipRecord,
        "npc_1"));
}

void testOrphanRelationshipRecordIsDetected()
{
    CharactersState characters;
    CharacterRelationshipsState relationships;

    relationships.byCharacterId.emplace("removed_npc", CharacterRelationshipData{});

    const CharacterStateIntegrityValidator validator;
    const auto issues = validator.validate(characters, relationships);

    require(issues.size() == 1);
    require(containsIssue(
        issues,
        CharacterStateIntegrityIssueType::OrphanRelationshipRecord,
        "removed_npc"));
}

void testCharacterIdentityMismatchIsDetected()
{
    CharactersState characters;
    CharacterRelationshipsState relationships;

    characters.byId.emplace("map_key", makeCharacter("different_id"));
    relationships.byCharacterId.emplace("map_key", CharacterRelationshipData{});

    const CharacterStateIntegrityValidator validator;
    const auto issues = validator.validate(characters, relationships);

    require(issues.size() == 1);
    require(containsIssue(
        issues,
        CharacterStateIntegrityIssueType::CharacterIdentityMismatch,
        "map_key"));
}

void testEmptyCharacterAndRelationshipIdsAreDetected()
{
    CharactersState characters;
    CharacterRelationshipsState relationships;

    characters.byId.emplace("", makeCharacter(""));
    relationships.byCharacterId.emplace("", CharacterRelationshipData{});

    const CharacterStateIntegrityValidator validator;
    const auto issues = validator.validate(characters, relationships);

    require(containsIssue(
        issues,
        CharacterStateIntegrityIssueType::EmptyCharacterId));
    require(containsIssue(
        issues,
        CharacterStateIntegrityIssueType::EmptyRelationshipCharacterId));
    require(containsIssue(
        issues,
        CharacterStateIntegrityIssueType::OrphanRelationshipRecord));
}

void testEmptyRelationshipMetricIdIsDetected()
{
    CharactersState characters;
    CharacterRelationshipsState relationships;

    characters.byId.emplace("npc_1", makeCharacter("npc_1"));
    relationships.byCharacterId.emplace("npc_1", CharacterRelationshipData{});
    relationships.byCharacterId.at("npc_1").values.emplace("", 42);

    const CharacterStateIntegrityValidator validator;
    const auto issues = validator.validate(characters, relationships);

    require(issues.size() == 1);
    require(containsIssue(
        issues,
        CharacterStateIntegrityIssueType::EmptyRelationshipValueId,
        "npc_1",
        ""));
}

void testValidatorDoesNotModifyState()
{
    CharactersState characters;
    CharacterRelationshipsState relationships;

    characters.byId.emplace("npc_1", makeCharacter("npc_1"));
    relationships.byCharacterId.emplace("orphan", CharacterRelationshipData{});

    const auto characterCount = characters.byId.size();
    const auto relationshipCount = relationships.byCharacterId.size();

    const CharacterStateIntegrityValidator validator;
    (void)validator.validate(characters, relationships);

    require(characters.byId.size() == characterCount);
    require(relationships.byCharacterId.size() == relationshipCount);
    require(characters.byId.find("npc_1") != characters.byId.end());
    require(relationships.byCharacterId.find("orphan") != relationships.byCharacterId.end());
}
}

int main()
{
    testConsistentStateHasNoIssues();
    testMissingRelationshipRecordIsDetected();
    testOrphanRelationshipRecordIsDetected();
    testCharacterIdentityMismatchIsDetected();
    testEmptyCharacterAndRelationshipIdsAreDetected();
    testEmptyRelationshipMetricIdIsDetected();
    testValidatorDoesNotModifyState();
}
