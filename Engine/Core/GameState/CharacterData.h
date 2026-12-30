#pragma once

#include "CharacterIdentity.h"

// Persistent, presentation-independent data describing one character.
// Identity is separated so other systems can refer to it without depending
// on the complete character model.
struct CharacterData
{
    CharacterIdentity identity;
};
