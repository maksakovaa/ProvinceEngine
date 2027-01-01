#pragma once

#include "CharactersState.h"
#include "CharacterRelationshipsState.h"
#include "../../Gameplay/Scenarios/ScenarioInstanceState.h"

#include <string>
#include <type_traits>
#include <utility>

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
    // Character currently selected for the HUD; empty means no selection.
    std::string activeCharacterId;
    CharacterRelationshipsState characterRelationships;
    ScenarioRuntimeState scenarios;
};

// Commit operation for loading a fully decoded and validated state.
// All member swaps are non-throwing with the current standard allocators.
inline void swap(GameState& lhs, GameState& rhs) noexcept
{
    static_assert(noexcept(lhs.world.currentLocationId.swap(rhs.world.currentLocationId)));
    static_assert(noexcept(lhs.characters.byId.swap(rhs.characters.byId)));
    static_assert(noexcept(lhs.characterRelationships.byCharacterId.swap(
        rhs.characterRelationships.byCharacterId)));
    static_assert(std::is_nothrow_swappable_v<ScenarioRuntimeState>);

    lhs.world.currentLocationId.swap(rhs.world.currentLocationId);
    std::swap(lhs.time.dayNumber, rhs.time.dayNumber);
    std::swap(lhs.time.minuteOfDay, rhs.time.minuteOfDay);
    lhs.characters.byId.swap(rhs.characters.byId);
    lhs.activeCharacterId.swap(rhs.activeCharacterId);
    lhs.characterRelationships.byCharacterId.swap(
        rhs.characterRelationships.byCharacterId);
    std::swap(lhs.scenarios, rhs.scenarios);
}

static_assert(std::is_nothrow_swappable_v<GameState>);
