#pragma once

#include "EventRegistry.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>

struct EventText
{
    std::string id;
    std::string displayName;
    std::string description;
};

enum class EventTextCatalogLoadStatus
{
    Loaded,
    InvalidJson,
    InvalidDocument
};

struct EventTextCatalogLoadResult
{
    EventTextCatalogLoadStatus status = EventTextCatalogLoadStatus::InvalidDocument;
    std::size_t loadedCount = 0;
    std::string errorPath;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == EventTextCatalogLoadStatus::Loaded;
    }
};

class EventTextCatalog final
{
public:
    EventTextCatalogLoadResult load(
        std::string_view document, const EventRegistry& registry);

    const EventText* find(std::string_view id) const;
    std::size_t size() const noexcept { return m_events.size(); }
    void clear() noexcept { m_events.clear(); }

private:
    std::unordered_map<std::string, EventText> m_events;
};
