#pragma once

#include "GameServiceRegistry.h"

#include <string_view>

class GameContext;

enum class GameServiceExecutionStatus
{
    Executed,
    NotFound
};

class GameServiceManager final
{
public:
    explicit GameServiceManager(GameServiceRegistry& registry) noexcept
        : m_registry(registry)
    {
    }

    GameServiceExecutionStatus execute(
        std::string_view serviceId, GameContext& context) const;
    bool contains(std::string_view serviceId) const noexcept;

private:
    GameServiceRegistry& m_registry;
};
