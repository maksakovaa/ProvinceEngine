#pragma once

#include "CharacterAttributes.h"
#include "CharacterIdentity.h"

// Persistent, presentation-independent data describing one character.
struct CharacterData
{
    CharacterIdentity identity;
    CharacterAttributes attributes;
};
