#pragma once

#include "../../Core/GameState/CharacterData.h"

#include <string>

class ICharacterRegistry
{
public:
    virtual ~ICharacterRegistry() = default;

    virtual bool add(CharacterData character) = 0;
    virtual bool remove(const std::string& id) = 0;
};
