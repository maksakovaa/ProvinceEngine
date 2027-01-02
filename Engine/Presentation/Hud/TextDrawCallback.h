#pragma once

#include "../Layout/GameScreenLayout.h"
#include "PresentationTextStyle.h"

#include <SDL3/SDL.h>

#include <functional>
#include <string_view>
#include <utility>

// Presentation requests text drawing without depending on a concrete platform renderer.
class PresentationTextDrawer
{
public:
    using Callback = std::function<void(
        const ScreenRect&,
        std::string_view,
        SDL_Color,
        PresentationTextStyle)>;

    PresentationTextDrawer() = default;
    template <typename Callable>
    PresentationTextDrawer(Callable&& callback)
        : m_callback(std::forward<Callable>(callback))
    {
    }

    void operator()(
        const ScreenRect& bounds,
        std::string_view text,
        SDL_Color color,
        PresentationTextStyle style = PresentationTextStyle::Regular) const
    {
        if (m_callback)
            m_callback(bounds, text, color, style);
    }

    explicit operator bool() const noexcept
    {
        return static_cast<bool>(m_callback);
    }

private:
    Callback m_callback;
};
