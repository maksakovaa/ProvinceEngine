#pragma once

#include "IGameTime.h"
#include "ITimeSystem.h"
#include "../Characters/INeedsTimeProcessor.h"
#include "../Characters/ICharacterEffectsSystem.h"

// Coordinates calendar advancement with time-dependent gameplay systems.
// GameLoop deltaTime must not be passed here: this API advances game time
// only when a scenario or gameplay action explicitly spends game minutes.
class GameTimeCoordinator final : public IGameTime
{
public:
    GameTimeCoordinator(
        ITimeSystem& time,
        INeedsTimeProcessor& needsTimeProcessor,
        ICharacterEffectsSystem& characterEffects) noexcept;

    int dayNumber() const noexcept override;
    int minuteOfDay() const noexcept override;

    bool advanceMinutes(int minutes, CharacterData& character) override;

private:
    ITimeSystem& m_time;
    INeedsTimeProcessor& m_needsTimeProcessor;
    ICharacterEffectsSystem& m_characterEffects;
};
