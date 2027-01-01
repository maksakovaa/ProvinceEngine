#pragma once

#include <string>

enum class CharacterStateIntegrityIssueType
{
    EmptyCharacterId,
    CharacterIdentityMismatch,
    MissingRelationshipRecord,
    EmptyRelationshipCharacterId,
    OrphanRelationshipRecord,
    EmptyRelationshipValueId,
    EmptyEffectId,
    DuplicateEffectId,
    InvalidEffectDuration,
    InvalidEffectStackCount
};

struct CharacterStateIntegrityIssue
{
    CharacterStateIntegrityIssueType type;
    std::string characterId;
    std::string valueId;
};
