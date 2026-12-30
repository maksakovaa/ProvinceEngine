#include "WorldService.h"

WorldService::WorldService(WorldState& state) noexcept
    : m_state(state)
{
}

std::string_view WorldService::currentLocationId() const noexcept
{
    return m_state.currentLocationId;
}

bool WorldService::setCurrentLocationId(std::string_view locationId)
{
    if (locationId.empty())
        return false;

    m_state.currentLocationId.assign(locationId);
    return true;
}
