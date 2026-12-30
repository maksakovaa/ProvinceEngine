#pragma once

#include "ITimeSystem.h"
#include "../../Core/GameState/GameState.h"

class TimeSystem final : public ITimeSystem
{
public:
    explicit TimeSystem(TimeState& state) noexcept;

    int dayNumber() const noexcept override;
    int minuteOfDay() const noexcept override;
    bool advanceMinutes(int minutes) override;

private:
    TimeState& m_state;
};
