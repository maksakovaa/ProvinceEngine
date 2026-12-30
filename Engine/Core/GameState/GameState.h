#pragma once

#include "CharactersState.h"
#include "CharacterRelationshipsState.h"

#include <string>

// Состояние мира не содержит SDL-объектов, указателей на UI
// или поведения игровых систем.
struct WorldState
{
    // Идентификатор текущей локации.
    // Пустая строка означает, что начальная локация ещё не назначена.
    std::string currentLocationId;
};

// Игровое время хранится независимо от систем отображения часов
// и календаря.
struct TimeState
{
    // Номер игрового дня. Отсчёт начинается с 1.
    int dayNumber = 1;

    // Количество минут с начала игрового дня: диапазон [0, 1439].
    int minuteOfDay = 0;
};

// Корневое состояние игрового мира. Содержит только данные;
// правила их изменения принадлежат соответствующим системам.
struct GameState
{
    WorldState world;
    TimeState time;
    CharactersState characters;
    CharacterRelationshipsState characterRelationships;
};
