#pragma once

#include "../../Resources/Media/MediaTypes.h"

#include <string>
#include <string_view>
#include <vector>

enum class LocationMediaLayout { Grid, Horizontal, Vertical };

class GameContext;

class Location
{
public:
    virtual ~Location();

    virtual std::string_view id() const noexcept = 0;
    virtual bool onEnter(GameContext& context);
    virtual void onExit(GameContext& context);
    virtual LocationMediaLayout mediaLayout() const noexcept { return LocationMediaLayout::Grid; }

    // All media resources requested during onEnter are presented in the Viewport.
    // They may be images, videos, or animations.
    const std::vector<MediaHandle>& presentationMedia() const noexcept { return m_mediaHandles; }

protected:
    MediaHandle requestMedia(
        GameContext& context, std::string_view mediaId, MediaType type);
    MediaHandle requestImage(GameContext& context, std::string_view mediaId);

private:
    friend class WorldService;
    bool activate(GameContext& context);
    void deactivate(GameContext& context) noexcept;

    std::vector<MediaHandle> m_mediaHandles;
};
