#include "EventRegistry.h"

#include <utility>

bool EventRegistry::add(std::unique_ptr<Event> event)
{
    if (!event || event->id().empty())
        return false;

    const std::string id(event->id());
    return m_events.emplace(id, std::move(event)).second;
}

Event* EventRegistry::find(std::string_view id) noexcept
{
    const auto it = m_events.find(std::string(id));
    return it == m_events.end() ? nullptr : it->second.get();
}

const Event* EventRegistry::find(std::string_view id) const noexcept
{
    const auto it = m_events.find(std::string(id));
    return it == m_events.end() ? nullptr : it->second.get();
}

bool EventRegistry::contains(std::string_view id) const noexcept
{
    return find(id) != nullptr;
}
