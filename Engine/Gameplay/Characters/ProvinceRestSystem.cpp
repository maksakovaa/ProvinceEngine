#include "ProvinceRestSystem.h"

#include <algorithm>
#include <limits>

namespace
{
constexpr int MinutesPerDay = 24 * 60;
constexpr int MinutesPerHour = 60;
constexpr int FullEnergy = 24;
constexpr int ShortSleepMinutes = 7 * MinutesPerHour;

int saturatedAdd(int value, long long amount) noexcept
{
    const long long result = static_cast<long long>(value) + amount;
    return static_cast<int>(std::clamp(
        result,
        static_cast<long long>(std::numeric_limits<int>::min()),
        static_cast<long long>(std::numeric_limits<int>::max())));
}

int saturatedMultiply(int value, int multiplier) noexcept
{
    return saturatedAdd(0, static_cast<long long>(value) * multiplier);
}
}

ProvinceRestSystem::ProvinceRestSystem(IGameTime& time) noexcept
    : m_time(time)
{
}

bool ProvinceRestSystem::sleep(
    CharacterData& character,
    const SleepRequest& request)
{
    if (request.alcoholLevel < 0 ||
        (request.alarmEnabled &&
         (request.alarmMinuteOfDay < 0 ||
          request.alarmMinuteOfDay >= MinutesPerDay)))
    {
        return false;
    }

    const int currentMinute = m_time.minuteOfDay();
    if (currentMinute < 0 || currentMinute >= MinutesPerDay)
        return false;

    // The QSP changes the character before calling stat. Keep a snapshot so
    // a rejected time advance cannot leave half-applied sleep effects.
    const CharacterData previousCharacter = character;

    character.needsProgress.noSleepTime = 0;
    character.rest.isSleeping = true;

    if (character.needs.food >= 8)
        character.condition.health = saturatedAdd(character.condition.health, 5);

    if (request.alcoholLevel > 1)
    {
        const int divisor = request.alcoholLevel >= 6
            ? 3
            : (request.alcoholLevel >= 3 ? 2 : 1);

        character.condition.mood /= divisor;
        character.needs.water = saturatedAdd(
            character.needs.water,
            -static_cast<long long>(request.alcoholLevel) * 3);
    }

    if (character.needs.energy > FullEnergy)
        character.needs.energy = FullEnergy;

    const int energyToRestore = FullEnergy - character.needs.energy;
    const int sleepRate = (request.alcoholLevel < 3 && !request.isSick) ? 3 : 2;

    // Preserve QSP integer division and its remainder-to-minutes conversion.
    const int calculatedSleepHours = energyToRestore / sleepRate;
    int extraSleepMinutes = 0;
    if (energyToRestore % 3 == 1)
        extraSleepMinutes = 20;
    else if (energyToRestore % 3 == 2)
        extraSleepMinutes = 40;

    const int predictedWakeMinute =
        currentMinute + calculatedSleepHours * MinutesPerHour + extraSleepMinutes;

    int elapsedMinutes = 0;
    int energyGain = 0;

    int alarmMinute = request.alarmMinuteOfDay;
    if (request.alarmEnabled && alarmMinute < currentMinute)
        alarmMinute += MinutesPerDay;

    if (request.alarmEnabled && predictedWakeMinute > alarmMinute)
    {
        elapsedMinutes = alarmMinute - currentMinute;

        // This intentionally mirrors the QSP alarm branch: unlike the
        // predicted duration calculation, it does not check the sickness flag.
        const int alarmEnergyRate = request.alcoholLevel < 3 ? 3 : 2;
        energyGain = saturatedMultiply(
            alarmEnergyRate,
            elapsedMinutes) / MinutesPerHour;
    }
    else if (character.needs.energy > 12)
    {
        elapsedMinutes =
            calculatedSleepHours * MinutesPerHour + extraSleepMinutes;
        energyGain = FullEnergy - character.needs.energy;
    }
    else
    {
        elapsedMinutes = ShortSleepMinutes;
        energyGain = 7 * 3;
    }

    character.needs.energy = saturatedAdd(
        character.needs.energy, energyGain);

    if (!m_time.advanceMinutes(elapsedMinutes, character))
    {
        character = previousCharacter;
        return false;
    }

    return true;
}

void ProvinceRestSystem::wakeUp(CharacterData& character) noexcept
{
    character.rest.isSleeping = false;
}
