#include "WorldService.h"
#include "LocationCatalog.h"

WorldService::WorldService(WorldState& state) noexcept
    : m_state(state)
{
}

void WorldService::setLocationCatalog(const LocationCatalog* catalog) noexcept
{
    m_locationCatalog = catalog;
}

std::string_view WorldService::currentLocationId() const noexcept
{
    return m_state.currentLocationId;
}

bool WorldService::setCurrentLocationId(std::string_view locationId)
{
    if (locationId.empty())
        return false;

    if (m_locationCatalog && !m_locationCatalog->find(locationId))
        return false;

    m_state.currentLocationId.assign(locationId);
    return true;
}
