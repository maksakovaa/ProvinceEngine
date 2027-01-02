#pragma once

#include "CharacterClothingStatusProvider.h"
#include "CharacterStatusProvider.h"

class CharacterStatusCoordinator
{
public:
    CharacterStatusCoordinator(
        const CharacterStatusProvider& generalStatuses,
        const CharacterClothingStatusProvider& clothingStatuses) noexcept
        : m_generalStatuses(generalStatuses),
          m_clothingStatuses(clothingStatuses)
    {
    }

    CharacterStatusList collect(const CharacterData& character) const;

private:
    const CharacterStatusProvider& m_generalStatuses;
    const CharacterClothingStatusProvider& m_clothingStatuses;
};
