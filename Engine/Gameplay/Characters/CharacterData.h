#pragma once

#include <string>

// Minimal runtime data for a game character.
// Gameplay-specific attributes can be added as the character system evolves.
struct CharacterData
{
    // Stable identifier used by scenarios, relationships and save data.
    std::string id;

    // Name displayed by the presentation layer.
    std::string displayName;
};
