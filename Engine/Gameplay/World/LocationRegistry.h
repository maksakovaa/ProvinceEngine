#pragma once

#include "Location.h"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

class LocationRegistry final
{
public:
    bool add(std::unique_ptr<Location> location);
    Location* find(std::string_view id) noexcept;
    const Location* find(std::string_view id) const noexcept;
    bool contains(std::string_view id) const noexcept;
    std::size_t size() const noexcept { return m_locations.size(); }

private:
    std::unordered_map<std::string, std::unique_ptr<Location>> m_locations;
};
