#include "GameTimeCoordinator.h"

#include <cstdint>

namespace
{
constexpr std::int64_t MinutesPerDay = 24 * 60;
constexpr std::int64_t MinutesPerHour = 60;

std::int64_t absoluteMinutes(int dayNumber, int minuteOfDay) noexcept
{
    return (static_cast<std::int64_t>(dayNumber) - 1) * MinutesPerDay
        + minuteOfDay;
}
}

GameTimeCoordinator::GameTimeCoordinator(
    ITimeSystem& time,
    INeedsTimeProcessor& needsTimeProcessor,
    ICharacterEffectsSystem& characterEffects) noexcept
    : m_time(time)
    , m_needsTimeProcessor(needsTimeProcessor)
    , m_characterEffects(characterEffects)
{
}

int GameTimeCoordinator::dayNumber() const noexcept
{
    return m_time.dayNumber();
}

int GameTimeCoordinator::minuteOfDay() const noexcept
{
    return m_time.minuteOfDay();
}

bool GameTimeCoordinator::advanceMinutes(
    int minutes,
    CharacterData& character)
{
    if (minutes < 0)
        return false;

    const std::int64_t previousTotal =
        absoluteMinutes(m_time.dayNumber(), m_time.minuteOfDay());

    if (!m_time.advanceMinutes(minutes))
        return false;

    const std::int64_t currentTotal =
        absoluteMinutes(m_time.dayNumber(), m_time.minuteOfDay());

    const std::int64_t previousHour = previousTotal / MinutesPerHour;
    const std::int64_t currentHour = currentTotal / MinutesPerHour;
    const std::int64_t elapsedHours = currentHour - previousHour;

    // Consequences and normalization run on every stat update, even if
    // this particular action did not cross a complete hour boundary.
    m_needsTimeProcessor.processHours(character, static_cast<int>(elapsedHours));

    const auto effectResult = m_characterEffects.advanceMinutes(
        character.identity.id, minutes);
    if (effectResult != CharacterEffectOperationResult::Success)
        return false;

    return true;
}
