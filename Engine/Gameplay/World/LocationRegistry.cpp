#include "LocationRegistry.h"

#include <utility>

bool LocationRegistry::add(std::unique_ptr<Location> location)
{
    if (!location || location->id().empty())
        return false;
    const std::string id(location->id());
    return m_locations.emplace(id, std::move(location)).second;
}

Location* LocationRegistry::find(std::string_view id) noexcept
{
    const auto it = m_locations.find(std::string(id));
    return it == m_locations.end() ? nullptr : it->second.get();
}

const Location* LocationRegistry::find(std::string_view id) const noexcept
{
    const auto it = m_locations.find(std::string(id));
    return it == m_locations.end() ? nullptr : it->second.get();
}

bool LocationRegistry::contains(std::string_view id) const noexcept
{
    return find(id) != nullptr;
}
