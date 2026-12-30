#include "TimeSystem.h"

#include <limits>

namespace
{
constexpr long long MinutesPerDay = 24LL * 60LL;
}

TimeSystem::TimeSystem(TimeState& state) noexcept
    : m_state(state)
{
}

int TimeSystem::dayNumber() const noexcept
{
    return m_state.dayNumber;
}

int TimeSystem::minuteOfDay() const noexcept
{
    return m_state.minuteOfDay;
}

bool TimeSystem::advanceMinutes(int minutes)
{
    if (minutes < 0 || m_state.dayNumber < 1 ||
        m_state.minuteOfDay < 0 || m_state.minuteOfDay >= MinutesPerDay)
    {
        return false;
    }

    const long long totalMinutes =
        static_cast<long long>(m_state.minuteOfDay) + minutes;
    const long long daysToAdd = totalMinutes / MinutesPerDay;

    if (daysToAdd > std::numeric_limits<int>::max() - m_state.dayNumber)
        return false;

    m_state.dayNumber += static_cast<int>(daysToAdd);
    m_state.minuteOfDay = static_cast<int>(totalMinutes % MinutesPerDay);
    return true;
}
