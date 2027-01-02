#pragma once

#include "LocationRegistry.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>

struct LocationText
{
    std::string id;
    std::string displayName;
    std::string description;
};

enum class LocationTextCatalogLoadStatus
{
    Loaded,
    InvalidJson,
    InvalidDocument
};

struct LocationTextCatalogLoadResult
{
    LocationTextCatalogLoadStatus status = LocationTextCatalogLoadStatus::InvalidDocument;
    std::size_t loadedCount = 0;
    std::string errorPath;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == LocationTextCatalogLoadStatus::Loaded;
    }
};

class LocationTextCatalog final
{
public:
    LocationTextCatalogLoadResult load(
        std::string_view document, const LocationRegistry& registry);

    const LocationText* find(std::string_view id) const;
    std::size_t size() const noexcept { return m_locations.size(); }
    void clear() noexcept { m_locations.clear(); }

private:
    std::unordered_map<std::string, LocationText> m_locations;
};
