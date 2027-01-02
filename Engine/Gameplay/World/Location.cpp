#include "Location.h"

#include "../Context/GameContext.h"


Location::~Location() = default;

bool Location::onEnter(GameContext& context)
{
    (void)context;
    return true;
}

void Location::onExit(GameContext& context)
{
    (void)context;
}

MediaHandle Location::requestMedia(
    GameContext& context, std::string_view mediaId, MediaType type)
{
    auto* loader = context.media();
    if (!loader || mediaId.empty())
        return {};

    const auto handle = loader->request(mediaId, type);
    if (!handle)
        return {};

    m_mediaHandles.push_back(handle);
    if (type == MediaType::Image && !m_presentationImage)
        m_presentationImage = handle;
    return handle;
}

MediaHandle Location::requestImage(GameContext& context, std::string_view mediaId)
{
    return requestMedia(context, mediaId, MediaType::Image);
}

bool Location::activate(GameContext& context)
{
    try
    {
        if (onEnter(context))
            return true;
    }
    catch (...)
    {
        // Treat failed entry as a rejected location transition.
    }

    deactivate(context);
    return false;
}

void Location::deactivate(GameContext& context) noexcept
{
    try
    {
        onExit(context);
    }
    catch (...)
    {
        // Resource release must still happen when a location exits.
    }

    if (auto* loader = context.media())
        for (const auto handle : m_mediaHandles)
            loader->release(handle);

    m_mediaHandles.clear();
    m_presentationImage = {};
}
