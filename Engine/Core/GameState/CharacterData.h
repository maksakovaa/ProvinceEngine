#pragma once

#include "CharacterAttributes.h"
#include "CharacterClothingState.h"
#include "CharacterCondition.h"
#include "CharacterIdentity.h"
#include "CharacterNeeds.h"
#include "CharacterNeedsProgress.h"
#include "CharacterRestState.h"
#include "CharacterEffect.h"

#include <vector>

// Persistent, presentation-independent data describing one character.
struct CharacterData
{
    CharacterIdentity identity;
    CharacterAttributes attributes;
    CharacterClothingState clothing;
    CharacterNeeds needs;
    CharacterNeedsProgress needsProgress;
    CharacterRestState rest;
    CharacterCondition condition;
    std::vector<CharacterEffect> activeEffects;
};
