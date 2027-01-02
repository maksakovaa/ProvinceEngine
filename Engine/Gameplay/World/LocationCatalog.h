#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct LocationDefinition
{
    std::string id;
    std::string displayName;
    std::string description;
};

enum class LocationCatalogLoadStatus
{
    Loaded,
    InvalidJson,
    InvalidDocument
};

struct LocationCatalogLoadResult
{
    LocationCatalogLoadStatus status = LocationCatalogLoadStatus::InvalidDocument;
    std::size_t loadedCount = 0;
    std::string errorPath;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == LocationCatalogLoadStatus::Loaded;
    }
};

class LocationCatalog final
{
public:
    LocationCatalogLoadResult load(std::string_view document);

    const LocationDefinition* find(std::string_view id) const noexcept;
    std::size_t size() const noexcept { return m_locations.size(); }
    void clear() noexcept { m_locations.clear(); }

private:
    std::unordered_map<std::string, LocationDefinition> m_locations;
};
