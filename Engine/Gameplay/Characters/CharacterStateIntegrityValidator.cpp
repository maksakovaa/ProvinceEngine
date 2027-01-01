#include "CharacterStateIntegrityValidator.h"

#include <string>
#include <unordered_set>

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

        std::unordered_set<std::string> effectIds;
        for (const auto& effect : character.activeEffects)
        {
            if (effect.id.empty())
            {
                issues.push_back({
                    CharacterStateIntegrityIssueType::EmptyEffectId,
                    characterKey,
                    effect.id
                });
            }
            else if (!effectIds.insert(effect.id).second)
            {
                issues.push_back({
                    CharacterStateIntegrityIssueType::DuplicateEffectId,
                    characterKey,
                    effect.id
                });
            }

            if (effect.remainingGameMinutes
                && *effect.remainingGameMinutes <= 0)
            {
                issues.push_back({
                    CharacterStateIntegrityIssueType::InvalidEffectDuration,
                    characterKey,
                    effect.id
                });
            }

            if (effect.stacks < 1)
            {
                issues.push_back({
                    CharacterStateIntegrityIssueType::InvalidEffectStackCount,
                    characterKey,
                    effect.id
                });
            }
        }
    }

    for (const auto& [relationshipCharacterId, relationship] : relationships.byCharacterId)
    {
        if (relationshipCharacterId.empty())
        {
            issues.push_back({
                CharacterStateIntegrityIssueType::EmptyRelationshipCharacterId,
                relationshipCharacterId,
                {}
            });
        }

        if (characters.byId.find(relationshipCharacterId) == characters.byId.end())
        {
            issues.push_back({
                CharacterStateIntegrityIssueType::OrphanRelationshipRecord,
                relationshipCharacterId,
                {}
            });
        }

        for (const auto& [valueId, value] : relationship.values)
        {
            (void)value;

            if (valueId.empty())
            {
                issues.push_back({
                    CharacterStateIntegrityIssueType::EmptyRelationshipValueId,
                    relationshipCharacterId,
                    valueId
                });
            }
        }
    }

    return issues;
}
