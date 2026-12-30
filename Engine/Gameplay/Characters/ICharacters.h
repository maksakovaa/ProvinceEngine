#pragma once

#include "../../Core/GameState/CharacterData.h"

#include <cstddef>
#include <string_view>

// Contract for accessing and managing game characters.
class ICharacters
{
public:
    virtual ~ICharacters() = default;

    virtual CharacterData* find(std::string_view id) = 0;
    virtual const CharacterData* find(std::string_view id) const = 0;

    // Rejects characters with an empty ID or an ID already in use.
    virtual bool add(CharacterData character) = 0;
    virtual bool remove(std::string_view id) = 0;

    virtual std::size_t size() const noexcept = 0;
};
