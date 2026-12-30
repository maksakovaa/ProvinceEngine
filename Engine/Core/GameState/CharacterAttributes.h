#pragma once

#include <string>
#include <unordered_map>

// Persistent numeric characteristics of a character.
// Keys are stable gameplay identifiers, not localized display labels.
// Rules, limits and derived values belong to gameplay systems.
struct CharacterAttributes
{
    std::unordered_map<std::string, int> values;
};
