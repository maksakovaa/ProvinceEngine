#pragma once

#include "../../Core/GameState/GameState.h"
#include "GameStateIntegrityIssue.h"

#include <vector>

class GameStateIntegrityValidator final
{
public:
    // Performs a read-only validation of structural GameState invariants.
    std::vector<GameStateIntegrityIssue> validate(
        const GameState& state) const;
};
