#pragma once

#include "../../Core/GameState/CharacterData.h"

#include <string_view>

// Internal lifecycle contract used by character-management coordination.
// Ordinary gameplay systems should depend on ICharacters instead.
class ICharacterRegistry
{
public:
    virtual ~ICharacterRegistry() = default;

    // Rejects empty IDs and IDs that are already registered.
    virtual bool add(CharacterData character) = 0;
    virtual bool remove(std::string_view id) = 0;
};
