#pragma once

#include <string>

// Stable identity shared by gameplay systems and scenario references.
struct CharacterIdentity
{
    // Stable identifier. It must not depend on the display name.
    std::string id;

    // Name shown by the presentation layer.
    std::string displayName;
};
