#include "LocationCatalog.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <initializer_list>
#include <utility>

namespace
{
using Json = nlohmann::json;

bool hasOnlyKeys(const Json& value,
                 std::initializer_list<std::string_view> allowed)
{
    if (!value.is_object())
        return false;
    for (auto it = value.begin(); it != value.end(); ++it)
    {
        bool known = false;
        for (const auto key : allowed)
            if (it.key() == key)
            {
                known = true;
                break;
            }
        if (!known)
            return false;
    }
    return true;
}
}

LocationCatalogLoadResult LocationCatalog::load(std::string_view document)
{
    Json root;
    try
    {
        root = Json::parse(document.begin(), document.end());
    }
    catch (const Json::exception& exception)
    {
        return {LocationCatalogLoadStatus::InvalidJson, 0, "$", exception.what()};
    }

    if (!hasOnlyKeys(root, {"schemaVersion", "locations"})
        || !root.contains("schemaVersion")
        || !root.at("schemaVersion").is_number_integer()
        || !root.contains("locations")
        || !root.at("locations").is_array())
        return {LocationCatalogLoadStatus::InvalidDocument, 0, "$",
                "Expected schemaVersion and locations fields"};

    const auto& version = root.at("schemaVersion");
    const bool supportedVersion = version.is_number_unsigned()
        ? version.get<std::uint64_t>() == 1
        : version.get<std::int64_t>() == 1;
    if (!supportedVersion)
        return {LocationCatalogLoadStatus::InvalidDocument, 0,
                "$.schemaVersion", "Unsupported location content schema version"};

    std::unordered_map<std::string, LocationDefinition> decoded;
    std::size_t index = 0;
    for (const auto& item : root.at("locations"))
    {
        const auto path = "$.locations[" + std::to_string(index) + "]";
        if (!hasOnlyKeys(item, {"id", "displayName", "description"})
            || !item.contains("id") || !item.at("id").is_string()
            || !item.contains("displayName") || !item.at("displayName").is_string()
            || (item.contains("description") && !item.at("description").is_string()))
            return {LocationCatalogLoadStatus::InvalidDocument, 0, path,
                    "Location requires string id/displayName and optional string description"};

        LocationDefinition location;
        location.id = item.at("id").get<std::string>();
        location.displayName = item.at("displayName").get<std::string>();
        if (item.contains("description"))
            location.description = item.at("description").get<std::string>();

        if (location.id.empty() || location.displayName.empty())
            return {LocationCatalogLoadStatus::InvalidDocument, 0, path,
                    "Location id and displayName must not be empty"};
        if (!decoded.emplace(location.id, std::move(location)).second)
            return {LocationCatalogLoadStatus::InvalidDocument, 0, path + ".id",
                    "Duplicate location ID"};
        ++index;
    }

    m_locations.swap(decoded);
    return {LocationCatalogLoadStatus::Loaded, index, {}, {}};
}

const LocationDefinition* LocationCatalog::find(std::string_view id) const
{
    const auto it = m_locations.find(std::string(id));
    return it == m_locations.end() ? nullptr : &it->second;
}
