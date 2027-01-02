#pragma once

#include "GameService.h"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>

class GameServiceRegistry final
{
public:
    bool add(std::unique_ptr<GameService> service);
    GameService* find(std::string_view id) noexcept;
    const GameService* find(std::string_view id) const noexcept;
    bool contains(std::string_view id) const noexcept;
    std::size_t size() const noexcept { return m_services.size(); }
    bool empty() const noexcept { return m_services.empty(); }
    std::vector<std::string> ids() const;

private:
    std::unordered_map<std::string, std::unique_ptr<GameService>> m_services;
};
