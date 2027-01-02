#include "MediaManager.h"

#include <limits>
#include <utility>

MediaManager::MediaManager(const MediaCatalog& catalog, IMediaBackend& backend)
    : m_catalog(catalog)
    , m_backend(backend)
{
}

MediaManager::~MediaManager()
{
    clear();
}

MediaHandle MediaManager::request(std::string_view mediaId, MediaType expectedType)
{
    std::lock_guard lock(m_mutex);

    const auto existing = m_byId.find(std::string(mediaId));
    if (existing != m_byId.end())
    {
        const auto* definition = m_catalog.find(mediaId);
        if (!definition || definition->type != expectedType)
            return {};

        ++existing->second.references;
        return existing->second.handle;
    }

    const auto* definition = m_catalog.find(mediaId);
    if (!definition || definition->type != expectedType
        || m_nextHandle == 0
        || m_nextHandle == std::numeric_limits<std::uint64_t>::max())
        return {};

    const auto backendHandle = m_backend.request(*definition);
    if (backendHandle == 0)
        return {};

    const MediaHandle handle{m_nextHandle++};
    Entry entry{handle, backendHandle, 1};
    const auto id = definition->id;

    m_byId.emplace(id, entry);
    m_idByHandle.emplace(handle.value(), id);
    return handle;
}

MediaLoadState MediaManager::state(MediaHandle handle) const noexcept
{
    if (!handle)
        return MediaLoadState::Unknown;

    std::lock_guard lock(m_mutex);
    const auto handleIt = m_idByHandle.find(handle.value());
    if (handleIt == m_idByHandle.end())
        return MediaLoadState::Unknown;

    const auto entryIt = m_byId.find(handleIt->second);
    if (entryIt == m_byId.end())
        return MediaLoadState::Unknown;

    return m_backend.state(entryIt->second.backendHandle);
}

void MediaManager::release(MediaHandle handle) noexcept
{
    if (!handle)
        return;

    std::lock_guard lock(m_mutex);
    const auto handleIt = m_idByHandle.find(handle.value());
    if (handleIt == m_idByHandle.end())
        return;

    const auto entryIt = m_byId.find(handleIt->second);
    if (entryIt == m_byId.end())
    {
        m_idByHandle.erase(handleIt);
        return;
    }

    if (entryIt->second.references > 1)
    {
        --entryIt->second.references;
        return;
    }

    m_backend.release(entryIt->second.backendHandle);
    m_byId.erase(entryIt);
    m_idByHandle.erase(handleIt);
}

void MediaManager::clear() noexcept
{
    std::lock_guard lock(m_mutex);
    for (const auto& [id, entry] : m_byId)
    {
        (void)id;
        m_backend.release(entry.backendHandle);
    }
    m_byId.clear();
    m_idByHandle.clear();
}

std::size_t MediaManager::activeResourceCount() const noexcept
{
    std::lock_guard lock(m_mutex);
    return m_byId.size();
}

std::size_t MediaManager::referenceCount(MediaHandle handle) const noexcept
{
    if (!handle)
        return 0;

    std::lock_guard lock(m_mutex);
    const auto handleIt = m_idByHandle.find(handle.value());
    if (handleIt == m_idByHandle.end())
        return 0;

    const auto entryIt = m_byId.find(handleIt->second);
    return entryIt == m_byId.end() ? 0 : entryIt->second.references;
}

MediaBackendHandle MediaManager::backendHandle(MediaHandle handle) const noexcept
{
    if (!handle)
        return 0;

    std::lock_guard lock(m_mutex);
    const auto handleIt = m_idByHandle.find(handle.value());
    if (handleIt == m_idByHandle.end())
        return 0;

    const auto entryIt = m_byId.find(handleIt->second);
    return entryIt == m_byId.end() ? 0 : entryIt->second.backendHandle;
}
