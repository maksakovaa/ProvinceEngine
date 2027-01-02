#pragma once

#include "../../Resources/Media/MediaTypes.h"

#include <string>
#include <string_view>
#include <vector>

class GameContext;

class Location
{
public:
    virtual ~Location();

    virtual std::string_view id() const noexcept = 0;
    virtual bool onEnter(GameContext& context);
    virtual void onExit(GameContext& context);

    // First media resource requested during onEnter is presented in the Viewport.
    // It may be an image, video, or animation.
    MediaHandle presentationMedia() const noexcept { return m_presentationMedia; }

protected:
    MediaHandle requestMedia(
        GameContext& context, std::string_view mediaId, MediaType type);
    MediaHandle requestImage(GameContext& context, std::string_view mediaId);

private:
    friend class WorldService;
    bool activate(GameContext& context);
    void deactivate(GameContext& context) noexcept;

    std::vector<MediaHandle> m_mediaHandles;
    MediaHandle m_presentationMedia;
};
