#pragma once

#include "../Characters/ICharacters.h"
#include "../Time/ITimeSystem.h"
#include "../World/IWorld.h"

// A narrow access point to gameplay capabilities.
// It exposes contracts, not concrete service implementations or raw state.
class GameContext final
{
public:
    GameContext(IWorld& world, ITimeSystem& time, ICharacters& characters) noexcept
        : m_world(world)
        , m_time(time)
        , m_characters(characters)
    {
    }

    IWorld& world() const noexcept { return m_world; }
    ITimeSystem& time() const noexcept { return m_time; }
    ICharacters& characters() const noexcept { return m_characters; }

private:
    IWorld& m_world;
    ITimeSystem& m_time;
    ICharacters& m_characters;
};
