#include "EventManager.h"

#include "Event.h"
#include "../Context/GameContext.h"

EventExecutionStatus EventManager::execute(
    std::string_view eventId, GameContext& context) const
{
    Event* event = m_registry.find(eventId);
    if (!event)
        return EventExecutionStatus::NotFound;

    event->execute(context);
    return EventExecutionStatus::Executed;
}

bool EventManager::contains(std::string_view eventId) const noexcept
{
    return m_registry.contains(eventId);
}
