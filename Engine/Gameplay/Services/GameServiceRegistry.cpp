#include "GameServiceRegistry.h"

#include <utility>

bool GameServiceRegistry::add(std::unique_ptr<GameService> service)
{
    if (!service || service->id().empty())
        return false;

    const std::string id(service->id());
    return m_services.emplace(id, std::move(service)).second;
}

GameService* GameServiceRegistry::find(std::string_view id) noexcept
{
    const auto it = m_services.find(std::string(id));
    return it == m_services.end() ? nullptr : it->second.get();
}

const GameService* GameServiceRegistry::find(std::string_view id) const noexcept
{
    const auto it = m_services.find(std::string(id));
    return it == m_services.end() ? nullptr : it->second.get();
}

bool GameServiceRegistry::contains(std::string_view id) const noexcept
{
    return find(id) != nullptr;
}
