#pragma once

#include "../../Core/GameState/CharactersState.h"
#include "../../Core/GameState/CharacterRelationshipsState.h"
#include "CharacterStateIntegrityIssue.h"

#include <vector>

class CharacterStateIntegrityValidator final
{
public:
    // Performs a read-only consistency check. It never repairs or mutates state.
    std::vector<CharacterStateIntegrityIssue> validate(
        const CharactersState& characters,
        const CharacterRelationshipsState& relationships) const;
};
