#pragma once

#include "CharacterData.h"

#include <string>
#include <unordered_map>

// Persistent collection of characters belonging to the current game.
struct CharactersState
{
    std::unordered_map<std::string, CharacterData> byId;
};
