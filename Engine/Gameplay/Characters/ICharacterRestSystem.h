#pragma once

#include "SleepRequest.h"

class CharacterData;

// Contract for entering and leaving a character's sleep state.
class ICharacterRestSystem
{
public:
    virtual ~ICharacterRestSystem() = default;

    // Advances game time and applies the selected game's sleep rules.
    // On failure, neither the character nor game time may be partially changed.
    virtual bool sleep(CharacterData& character, const SleepRequest& request) = 0;

    // Ends the current sleep state. Calling this more than once is harmless.
    virtual void wakeUp(CharacterData& character) noexcept = 0;
};
