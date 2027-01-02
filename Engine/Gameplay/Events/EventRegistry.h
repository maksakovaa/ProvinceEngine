#pragma once

#include "Event.h"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

class EventRegistry final
{
public:
    bool add(std::unique_ptr<Event> event);
    Event* find(std::string_view id) noexcept;
    const Event* find(std::string_view id) const noexcept;
    bool contains(std::string_view id) const noexcept;
    std::size_t size() const noexcept { return m_events.size(); }
    bool empty() const noexcept { return m_events.empty(); }

private:
    std::unordered_map<std::string, std::unique_ptr<Event>> m_events;
};
