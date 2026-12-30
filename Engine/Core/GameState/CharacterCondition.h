#pragma once

// Persistent condition values that can change during gameplay.
// Gameplay systems define valid ranges and rules for modifying them.
struct CharacterCondition
{
    int health = 100;
    int mood = 100;
};
