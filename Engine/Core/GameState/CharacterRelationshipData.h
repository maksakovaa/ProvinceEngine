#pragma once

#include <string>
#include <unordered_map>

// Persistent relationship metrics between one NPC and the player.
// Metric identifiers are stable, non-localized keys.
struct CharacterRelationshipData
{
    std::unordered_map<std::string, int> values;
};
