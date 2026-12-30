#pragma once

#include "../Time/ITimeSystem.h"
#include "../World/IWorld.h"

// A narrow access point to gameplay capabilities.
// It exposes contracts, not concrete service implementations or raw state.
class GameContext final
{
public:
    GameContext(IWorld& world, ITimeSystem& time) noexcept
        : m_world(world), m_time(time)
    {
    }

    IWorld& world() const noexcept { return m_world; }
    ITimeSystem& time() const noexcept { return m_time; }

private:
    IWorld& m_world;
    ITimeSystem& m_time;
};
