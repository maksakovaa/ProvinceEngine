#pragma once

#include "ICharacterRestSystem.h"
#include "../Time/IGameTime.h"

// Province-specific sleep calculation extracted from the original QSP bed
// location. The character remains asleep until wakeUp() is called.
class ProvinceRestSystem final : public ICharacterRestSystem
{
public:
    explicit ProvinceRestSystem(IGameTime& time) noexcept;

    bool sleep(CharacterData& character, const SleepRequest& request) override;
    bool wakeUp(CharacterData& character, WakeUpMode mode) override;

private:
    IGameTime& m_time;
};
