#include "EventTextCatalog.h"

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

EventTextCatalogLoadResult EventTextCatalog::load(
    std::string_view document, const EventRegistry& registry)
{
    Json root;
    try
    {
        root = Json::parse(document.begin(), document.end());
    }
    catch (const Json::exception& exception)
    {
        return {EventTextCatalogLoadStatus::InvalidJson, 0, "$", exception.what()};
    }

    if (!hasOnlyKeys(root, {"schemaVersion", "events"})
        || !root.contains("schemaVersion")
        || !root.at("schemaVersion").is_number_integer()
        || !root.contains("events")
        || !root.at("events").is_array())
    {
        return {EventTextCatalogLoadStatus::InvalidDocument, 0, "$",
                "Expected schemaVersion and events fields"};
    }

    const auto& version = root.at("schemaVersion");
    const bool supportedVersion = version.is_number_unsigned()
        ? version.get<std::uint64_t>() == 1
        : version.get<std::int64_t>() == 1;
    if (!supportedVersion)
    {
        return {EventTextCatalogLoadStatus::InvalidDocument, 0,
                "$.schemaVersion", "Unsupported event text schema version"};
    }

    std::unordered_map<std::string, EventText> decoded;
    std::size_t index = 0;
    for (const auto& item : root.at("events"))
    {
        const auto path = "$.events[" + std::to_string(index) + "]";
        if (!hasOnlyKeys(item, {"id", "displayName", "description"})
            || !item.contains("id") || !item.at("id").is_string()
            || !item.contains("displayName") || !item.at("displayName").is_string()
            || (item.contains("description") && !item.at("description").is_string()))
        {
            return {EventTextCatalogLoadStatus::InvalidDocument, 0, path,
                    "Event text requires string id/displayName and optional string description"};
        }

        EventText event;
        event.id = item.at("id").get<std::string>();
        event.displayName = item.at("displayName").get<std::string>();
        if (item.contains("description"))
            event.description = item.at("description").get<std::string>();

        if (event.id.empty() || event.displayName.empty())
        {
            return {EventTextCatalogLoadStatus::InvalidDocument, 0, path,
                    "Event text id and displayName must not be empty"};
        }
        if (!registry.contains(event.id))
        {
            return {EventTextCatalogLoadStatus::InvalidDocument, 0, path + ".id",
                    "Event text refers to an unregistered C++ event"};
        }
        if (!decoded.emplace(event.id, std::move(event)).second)
        {
            return {EventTextCatalogLoadStatus::InvalidDocument, 0, path + ".id",
                    "Duplicate event text ID"};
        }
        ++index;
    }

    m_events.swap(decoded);
    return {EventTextCatalogLoadStatus::Loaded, index, {}, {}};
}

const EventText* EventTextCatalog::find(std::string_view id) const
{
    const auto it = m_events.find(std::string(id));
    return it == m_events.end() ? nullptr : &it->second;
}
