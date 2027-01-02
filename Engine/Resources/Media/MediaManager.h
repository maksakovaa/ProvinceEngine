#pragma once

#include "IMediaBackend.h"
#include "IMediaLoader.h"
#include "MediaCatalog.h"

#include <cstddef>
#include <mutex>
#include <string>
#include <unordered_map>

class MediaManager final : public IMediaLoader
{
public:
    MediaManager(const MediaCatalog& catalog, IMediaBackend& backend);
    ~MediaManager() override;


    MediaHandle request(std::string_view mediaId, MediaType expectedType) override;
    MediaLoadState state(MediaHandle handle) const noexcept override;
    void release(MediaHandle handle) noexcept override;
    void clear() noexcept;

    std::size_t activeResourceCount() const noexcept;
    std::size_t referenceCount(MediaHandle handle) const noexcept;
    MediaBackendHandle backendHandle(MediaHandle handle) const noexcept;

private:
    struct Entry
    {
        MediaHandle handle;
        MediaBackendHandle backendHandle = 0;
        std::size_t references = 0;
    };

    const MediaCatalog& m_catalog;
    IMediaBackend& m_backend;
    mutable std::mutex m_mutex;
    std::unordered_map<MediaId, Entry> m_byId;
    std::unordered_map<std::uint64_t, MediaId> m_idByHandle;
    std::uint64_t m_nextHandle = 1;
};
