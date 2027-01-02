#pragma once

#include "MediaTypes.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>

enum class MediaCatalogLoadStatus
{
    Loaded,
    InvalidJson,
    InvalidDocument
};

struct MediaCatalogLoadResult
{
    MediaCatalogLoadStatus status = MediaCatalogLoadStatus::InvalidDocument;
    std::size_t loadedCount = 0;
    std::string errorPath;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == MediaCatalogLoadStatus::Loaded;
    }
};

class MediaCatalog final
{
public:
    MediaCatalogLoadResult load(std::string_view document);

    const MediaDefinition* find(std::string_view id) const;
    std::size_t size() const noexcept { return m_media.size(); }
    void clear() noexcept { m_media.clear(); }

private:
    std::unordered_map<MediaId, MediaDefinition> m_media;
};
