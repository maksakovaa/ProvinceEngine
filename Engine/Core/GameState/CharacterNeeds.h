#pragma once

// Persistent needs that change during gameplay.
// Values are stored without applying gameplay rules or clamping here.
struct CharacterNeeds
{
    // Food and water reserves, plus sleep/energy level.
    // The game rules define their ranges and how they change over time.
    int food = 24;
    int water = 24;
    int energy = 24;
};
