#include "GameServiceTextCatalog.h"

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
        {
            if (it.key() == key)
            {
                known = true;
                break;
            }
        }
        if (!known)
            return false;
    }
    return true;
}
}

GameServiceTextCatalogLoadResult GameServiceTextCatalog::load(
    std::string_view document, const GameServiceRegistry& registry)
{
    Json root;
    try
    {
        root = Json::parse(document.begin(), document.end());
    }
    catch (const Json::exception& exception)
    {
        return {GameServiceTextCatalogLoadStatus::InvalidJson, 0, "$", exception.what()};
    }

    if (!hasOnlyKeys(root, {"schemaVersion", "services"})
        || !root.contains("schemaVersion")
        || !root.at("schemaVersion").is_number_integer()
        || !root.contains("services")
        || !root.at("services").is_array())
    {
        return {GameServiceTextCatalogLoadStatus::InvalidDocument, 0, "$",
                "Expected schemaVersion and services fields"};
    }

    const auto& version = root.at("schemaVersion");
    const bool supportedVersion = version.is_number_unsigned()
        ? version.get<std::uint64_t>() == 1
        : version.get<std::int64_t>() == 1;
    if (!supportedVersion)
    {
        return {GameServiceTextCatalogLoadStatus::InvalidDocument, 0,
                "$.schemaVersion", "Unsupported service text schema version"};
    }

    std::unordered_map<std::string, GameServiceText> decoded;
    std::size_t index = 0;
    for (const auto& item : root.at("services"))
    {
        const auto path = "$.services[" + std::to_string(index) + "]";
        if (!hasOnlyKeys(item, {"id", "displayName", "description"})
            || !item.contains("id") || !item.at("id").is_string()
            || !item.contains("displayName") || !item.at("displayName").is_string()
            || (item.contains("description") && !item.at("description").is_string()))
        {
            return {GameServiceTextCatalogLoadStatus::InvalidDocument, 0, path,
                    "Service text requires string id/displayName and optional string description"};
        }

        GameServiceText service;
        service.id = item.at("id").get<std::string>();
        service.displayName = item.at("displayName").get<std::string>();
        if (item.contains("description"))
            service.description = item.at("description").get<std::string>();

        if (service.id.empty() || service.displayName.empty())
        {
            return {GameServiceTextCatalogLoadStatus::InvalidDocument, 0, path,
                    "Service text id and displayName must not be empty"};
        }
        if (!registry.contains(service.id))
        {
            return {GameServiceTextCatalogLoadStatus::InvalidDocument, 0, path + ".id",
                    "Service text refers to an unregistered C++ service"};
        }
        if (!decoded.emplace(service.id, std::move(service)).second)
        {
            return {GameServiceTextCatalogLoadStatus::InvalidDocument, 0, path + ".id",
                    "Duplicate service text ID"};
        }
        ++index;
    }

    m_services.swap(decoded);
    return {GameServiceTextCatalogLoadStatus::Loaded, index, {}, {}};
}

const GameServiceText* GameServiceTextCatalog::find(std::string_view id) const
{
    const auto it = m_services.find(std::string(id));
    return it == m_services.end() ? nullptr : &it->second;
}
