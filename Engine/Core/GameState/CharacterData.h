#pragma once

#include "CharacterAttributes.h"
#include "CharacterIdentity.h"
#include "CharacterNeeds.h"

// Persistent, presentation-independent data describing one character.
struct CharacterData
{
    CharacterIdentity identity;
    CharacterAttributes attributes;
    CharacterNeeds needs;
};
