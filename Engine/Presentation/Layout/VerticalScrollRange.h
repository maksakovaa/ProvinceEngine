#pragma once

#include <algorithm>

struct VerticalScrollRange
{
    static int maximumOffset(int contentHeight, int viewportHeight) noexcept
    {
        return std::max(0, contentHeight - std::max(0, viewportHeight));
    }

    static int clampOffset(
        int offset,
        int contentHeight,
        int viewportHeight) noexcept
    {
        return std::clamp(
            offset, 0, maximumOffset(contentHeight, viewportHeight));
    }

    static int scroll(
        int offset,
        int deltaPixels,
        int contentHeight,
        int viewportHeight) noexcept
    {
        const int maximum = maximumOffset(contentHeight, viewportHeight);
        const auto requested = static_cast<long long>(offset)
            + static_cast<long long>(deltaPixels);
        return static_cast<int>(std::clamp(
            requested, 0LL, static_cast<long long>(maximum)));
    }
};
