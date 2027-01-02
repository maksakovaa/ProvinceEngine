#include "LocationTextCatalog.h"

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

LocationTextCatalogLoadResult LocationTextCatalog::load(
    std::string_view document, const LocationRegistry& registry)
{
    Json root;
    try
    {
        root = Json::parse(document.begin(), document.end());
    }
    catch (const Json::exception& exception)
    {
        return {LocationTextCatalogLoadStatus::InvalidJson, 0, "$", exception.what()};
    }

    if (!hasOnlyKeys(root, {"schemaVersion", "locations"})
        || !root.contains("schemaVersion")
        || !root.at("schemaVersion").is_number_integer()
        || !root.contains("locations")
        || !root.at("locations").is_array())
        return {LocationTextCatalogLoadStatus::InvalidDocument, 0, "$",
                "Expected schemaVersion and locations fields"};

    const auto& version = root.at("schemaVersion");
    const bool supportedVersion = version.is_number_unsigned()
        ? version.get<std::uint64_t>() == 1
        : version.get<std::int64_t>() == 1;
    if (!supportedVersion)
        return {LocationTextCatalogLoadStatus::InvalidDocument, 0,
                "$.schemaVersion", "Unsupported location text schema version"};

    std::unordered_map<std::string, LocationText> decoded;
    std::size_t index = 0;
    for (const auto& item : root.at("locations"))
    {
        const auto path = "$.locations[" + std::to_string(index) + "]";
        if (!hasOnlyKeys(item, {"id", "displayName", "description"})
            || !item.contains("id") || !item.at("id").is_string()
            || !item.contains("displayName") || !item.at("displayName").is_string()
            || (item.contains("description") && !item.at("description").is_string()))
            return {LocationTextCatalogLoadStatus::InvalidDocument, 0, path,
                    "Location text requires string id/displayName and optional string description"};

        LocationText location;
        location.id = item.at("id").get<std::string>();
        location.displayName = item.at("displayName").get<std::string>();
        if (item.contains("description"))
            location.description = item.at("description").get<std::string>();

        if (location.id.empty() || location.displayName.empty())
            return {LocationTextCatalogLoadStatus::InvalidDocument, 0, path,
                    "Location text id and displayName must not be empty"};
        if (!registry.contains(location.id))
            return {LocationTextCatalogLoadStatus::InvalidDocument, 0, path + ".id",
                    "Location text refers to an unregistered C++ location"};
        if (!decoded.emplace(location.id, std::move(location)).second)
            return {LocationTextCatalogLoadStatus::InvalidDocument, 0, path + ".id",
                    "Duplicate location text ID"};
        ++index;
    }

    m_locations.swap(decoded);
    return {LocationTextCatalogLoadStatus::Loaded, index, {}, {}};
}

const LocationText* LocationTextCatalog::find(std::string_view id) const
{
    const auto it = m_locations.find(std::string(id));
    return it == m_locations.end() ? nullptr : &it->second;
}
