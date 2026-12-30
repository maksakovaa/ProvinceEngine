#pragma once

#include "CharacterRelationshipData.h"

#include <string>
#include <unordered_map>

// Relationship metrics are stored separately from character data.
// Each key is an NPC ID; values describe that NPC's relationship with the player.
struct CharacterRelationshipsState
{
    std::unordered_map<std::string, CharacterRelationshipData> byCharacterId;
};
