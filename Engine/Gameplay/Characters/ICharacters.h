#pragma once

#include "../../Core/GameState/CharacterData.h"

#include <cstddef>
#include <string_view>

// Contract for accessing registered game characters.
// Lifecycle operations belong to the internal ICharacterRegistry contract.
class ICharacters
{
public:
    virtual ~ICharacters() = default;

    virtual CharacterData* find(std::string_view id) = 0;
    virtual const CharacterData* find(std::string_view id) const = 0;

    virtual std::size_t size() const noexcept = 0;
};
