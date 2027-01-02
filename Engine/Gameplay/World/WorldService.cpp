#include "WorldService.h"

#include "../Context/GameContext.h"

WorldService::WorldService(WorldState& state) noexcept
    : m_state(state)
{
}

bool WorldService::setLocationRuntime(
    LocationRegistry* registry, GameContext* context)
{
    if (m_currentLocation && m_context)
        m_currentLocation->deactivate(*m_context);

    m_currentLocation = nullptr;
    m_locationRegistry = registry;
    m_context = context;
    if (!m_locationRegistry || !m_context)
        return false;
    if (m_state.currentLocationId.empty())
        return true;
    return setCurrentLocationId(m_state.currentLocationId);
}

std::string_view WorldService::currentLocationId() const noexcept
{
    return m_state.currentLocationId;
}

bool WorldService::setCurrentLocationId(std::string_view locationId)
{
    if (locationId.empty())
        return false;

    if (!m_locationRegistry)
    {
        m_state.currentLocationId.assign(locationId);
        return true;
    }

    auto* next = m_locationRegistry->find(locationId);
    if (!next || !m_context)
        return false;
    if (next == m_currentLocation)
        return true;
    if (!next->activate(*m_context))
        return false;

    if (m_currentLocation)
        m_currentLocation->deactivate(*m_context);

    m_currentLocation = next;
    m_state.currentLocationId.assign(locationId);
    return true;
}

const std::vector<MediaHandle>& WorldService::currentLocationMedia() const noexcept
{
    static const std::vector<MediaHandle> empty;
    return m_currentLocation ? m_currentLocation->presentationMedia() : empty;
}

LocationMediaLayout WorldService::currentLocationMediaLayout() const noexcept
{
    return m_currentLocation ? m_currentLocation->mediaLayout() : LocationMediaLayout::Grid;
}

void WorldService::shutdown() noexcept
{
    if (m_currentLocation && m_context)
        m_currentLocation->deactivate(*m_context);
    m_currentLocation = nullptr;
}
