#include "GameServiceManager.h"

#include "GameService.h"
#include "../Context/GameContext.h"

GameServiceExecutionStatus GameServiceManager::execute(
    std::string_view serviceId, GameContext& context) const
{
    GameService* service = m_registry.find(serviceId);
    if (!service)
        return GameServiceExecutionStatus::NotFound;

    service->execute(context);
    return GameServiceExecutionStatus::Executed;
}

bool GameServiceManager::contains(std::string_view serviceId) const noexcept
{
    return m_registry.contains(serviceId);
}
