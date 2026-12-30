#pragma once

#include <string>

// Persistent, presentation-independent data describing one character.
struct CharacterData
{
    // Stable identifier used by scenarios and other gameplay systems.
    std::string id;

    // Display name. Localization can be introduced separately later.
    std::string displayName;
};
