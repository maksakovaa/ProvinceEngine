#pragma once

#include "SleepRequest.h"

class CharacterData;

enum class WakeUpMode
{
    GetUp,
    GetDressed
};

// Contract for entering and leaving a character's sleep state.
class ICharacterRestSystem
{
public:
    virtual ~ICharacterRestSystem() = default;

    // Advances game time and applies the selected game's sleep rules.
    // On failure, neither the character nor game time may be partially changed.
    virtual bool sleep(CharacterData& character, const SleepRequest& request) = 0;

    // Ends sleep. GetDressed advances game time by 15 minutes; GetUp does not.
    // Calling this when the character is already awake is harmless.
    virtual bool wakeUp(CharacterData& character, WakeUpMode mode) = 0;
};
