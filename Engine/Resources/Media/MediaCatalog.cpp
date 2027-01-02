#include "MediaCatalog.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <initializer_list>
#include <utility>

namespace
{
using Json = nlohmann::json;

bool hasOnlyKeys(const Json& value, std::initializer_list<std::string_view> allowed)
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

bool parseMediaType(std::string_view value, MediaType& output)
{
    if (value == "image")
        output = MediaType::Image;
    else if (value == "video")
        output = MediaType::Video;
    else if (value == "animation")
        output = MediaType::Animation;
    else
        return false;
    return true;
}
}

MediaCatalogLoadResult MediaCatalog::load(std::string_view document)
{
    Json root;
    try
    {
        root = Json::parse(document.begin(), document.end());
    }
    catch (const Json::exception& exception)
    {
        return {MediaCatalogLoadStatus::InvalidJson, 0, "$", exception.what()};
    }

    if (!hasOnlyKeys(root, {"schemaVersion", "media"})
        || !root.contains("schemaVersion")
        || !root.at("schemaVersion").is_number_integer()
        || !root.contains("media")
        || !root.at("media").is_array())
        return {MediaCatalogLoadStatus::InvalidDocument, 0, "$",
                "Expected schemaVersion and media fields"};

    const auto& version = root.at("schemaVersion");
    const bool supportedVersion = version.is_number_unsigned()
        ? version.get<std::uint64_t>() == 1
        : version.get<std::int64_t>() == 1;
    if (!supportedVersion)
        return {MediaCatalogLoadStatus::InvalidDocument, 0,
                "$.schemaVersion", "Unsupported media catalog schema version"};

    std::unordered_map<MediaId, MediaDefinition> decoded;
    std::size_t index = 0;
    for (const auto& item : root.at("media"))
    {
        const auto path = "$.media[" + std::to_string(index) + "]";
        if (!hasOnlyKeys(item, {"id", "type", "path"})
            || !item.contains("id") || !item.at("id").is_string()
            || !item.contains("type") || !item.at("type").is_string()
            || !item.contains("path") || !item.at("path").is_string())
            return {MediaCatalogLoadStatus::InvalidDocument, 0, path,
                    "Media entry requires string id, type, and path"};

        MediaDefinition definition;
        definition.id = item.at("id").get<std::string>();
        definition.path = item.at("path").get<std::string>();
        if (definition.id.empty() || definition.path.empty()
            || !parseMediaType(item.at("type").get_ref<const std::string&>(),
                               definition.type))
            return {MediaCatalogLoadStatus::InvalidDocument, 0, path,
                    "Media ID/path must be non-empty and type must be image, video, or animation"};

        if (!decoded.emplace(definition.id, std::move(definition)).second)
            return {MediaCatalogLoadStatus::InvalidDocument, 0, path + ".id",
                    "Duplicate media ID"};
        ++index;
    }

    m_media.swap(decoded);
    return {MediaCatalogLoadStatus::Loaded, index, {}, {}};
}

const MediaDefinition* MediaCatalog::find(std::string_view id) const
{
    const auto it = m_media.find(std::string(id));
    return it == m_media.end() ? nullptr : &it->second;
}
