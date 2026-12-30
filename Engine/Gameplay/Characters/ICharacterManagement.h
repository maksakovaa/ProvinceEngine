#pragma once

#include "../../Core/GameState/CharacterData.h"

#include <string_view>

// Public lifecycle API. Implemented by CharacterCoordinator so callers
// cannot register or remove characters in only one of the related stores.
class ICharacterManagement
{
public:
    virtual ~ICharacterManagement() = default;

    virtual bool registerCharacter(CharacterData character) = 0;
    virtual bool removeCharacter(std::string_view characterId) = 0;
};
