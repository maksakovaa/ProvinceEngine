#pragma once

#include <string_view>

class GameContext;

class GameService
{
public:
    virtual ~GameService() = default;

    virtual std::string_view id() const noexcept = 0;
    virtual void execute(GameContext& context) = 0;
};
