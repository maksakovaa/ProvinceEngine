#pragma once

#include "../Layout/GameScreenLayout.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <string>
#include <vector>

struct StatsHudMetric
{
    std::string label;
    int value = 0;
    int maximum = 0;
};

struct StatsHudViewData
{
    std::string characterName;
    std::vector<StatsHudMetric> metrics;
};

class StatsHud
{
public:
    static void render(
        SDL_Renderer* renderer,
        const ScreenRect& bounds,
        const StatsHudViewData& data)
    {
        if (!renderer || bounds.width < 8 || bounds.height < 8)
            return;

        SDL_SetRenderDrawColor(renderer, 225, 230, 238, 255);

        const std::string heading = data.characterName.empty()
            ? std::string("Character stats")
            : data.characterName;
        SDL_RenderDebugText(
            renderer,
            static_cast<float>(bounds.x + 10),
            static_cast<float>(bounds.y + 10),
            heading.c_str());

        if (data.metrics.empty())
        {
            SDL_RenderDebugText(
                renderer,
                static_cast<float>(bounds.x + 10),
                static_cast<float>(bounds.y + 34),
                "No character selected");
            return;
        }

        const int rowHeight = 22;
        const int visibleRows = std::max(0, (bounds.height - 34) / rowHeight);
        const auto count = std::min(
            data.metrics.size(),
            static_cast<std::size_t>(visibleRows));

        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& metric = data.metrics[i];
            const std::string line = metric.label + ": "
                + std::to_string(metric.value)
                + (metric.maximum > 0
                    ? " / " + std::to_string(metric.maximum)
                    : std::string{});

            SDL_RenderDebugText(
                renderer,
                static_cast<float>(bounds.x + 10),
                static_cast<float>(bounds.y + 34 + static_cast<int>(i) * rowHeight),
                line.c_str());
        }
    }
};
