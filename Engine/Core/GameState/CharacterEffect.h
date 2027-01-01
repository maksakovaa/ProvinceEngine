#pragma once

#include <optional>
#include <string>

// Persistent gameplay state for one active character effect.
// A missing duration means the effect does not expire automatically.
struct CharacterEffect
{
    std::string id;
    std::optional<int> remainingGameMinutes;
    int stacks = 1;
};
