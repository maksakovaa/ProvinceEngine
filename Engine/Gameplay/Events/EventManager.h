#pragma once

#include "EventRegistry.h"

#include <string_view>

class GameContext;

enum class EventExecutionStatus
{
    Executed,
    NotFound
};

class EventManager final
{
public:
    explicit EventManager(EventRegistry& registry) noexcept
        : m_registry(registry)
    {
    }

    EventExecutionStatus execute(std::string_view eventId, GameContext& context) const;

private:
    EventRegistry& m_registry;
};
