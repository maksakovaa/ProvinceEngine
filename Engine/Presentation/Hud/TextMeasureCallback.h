#pragma once

#include "PresentationTextStyle.h"

#include <algorithm>
#include <functional>
#include <string_view>
#include <utility>

struct PresentationTextSize
{
    int width = 0;
    int height = 0;
};

// Presentation can request wrapped-text measurements without depending on SDL_ttf.
class PresentationTextMeasurer
{
public:
    using Callback = std::function<PresentationTextSize(
        std::string_view,
        int,
        PresentationTextStyle)>;

    PresentationTextMeasurer() = default;

    template <typename Callable>
    PresentationTextMeasurer(Callable&& callback)
        : m_callback(std::forward<Callable>(callback))
    {
    }

    PresentationTextSize measureWrapped(
        std::string_view text,
        int maxWidth,
        PresentationTextStyle style = PresentationTextStyle::Regular) const
    {
        if (text.empty() || maxWidth <= 0 || !m_callback)
            return {};

        auto result = m_callback(text, maxWidth, style);
        result.width = std::clamp(result.width, 0, maxWidth);
        result.height = std::max(0, result.height);
        return result;
    }

    explicit operator bool() const noexcept
    {
        return static_cast<bool>(m_callback);
    }

private:
    Callback m_callback;
};
