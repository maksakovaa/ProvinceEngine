#include "CharacterStateIntegrityValidator.h"

#include <string>

std::vector<CharacterStateIntegrityIssue> CharacterStateIntegrityValidator::validate(
    const CharactersState& characters,
    const CharacterRelationshipsState& relationships) const
{
    std::vector<CharacterStateIntegrityIssue> issues;

    for (const auto& [characterKey, character] : characters.byId)
    {
        if (characterKey.empty())
        {
            issues.push_back({
                CharacterStateIntegrityIssueType::EmptyCharacterId,
                characterKey,
                {}
            });
        }

        if (character.identity.id != characterKey)
        {
            issues.push_back({
                CharacterStateIntegrityIssueType::CharacterIdentityMismatch,
                characterKey,
                {}
            });
        }

        if (relationships.byCharacterId.find(characterKey)
            == relationships.byCharacterId.end())
        {
            issues.push_back({
                CharacterStateIntegrityIssueType::MissingRelationshipRecord,
                characterKey,
                {}
            });
        }

    }

    return issues;
}
