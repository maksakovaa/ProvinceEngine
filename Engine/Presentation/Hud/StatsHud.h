#pragma once

#include "../Layout/GameScreenLayout.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

struct StatsHudProgressValue
{
    int value = 0;
    int minimum = 0;
    int maximum = 100;
};

using StatsHudMetricValue = std::variant<int, std::string, StatsHudProgressValue>;

struct StatsHudMetric
{
    std::string id;
    std::string label;
    StatsHudMetricValue value = 0;
    int order = 0;
    bool visible = true;
};

struct StatsHudViewData
{
    std::string characterName;
    std::string primarySectionTitle = "Needs and condition";
    std::string additionalSectionTitle = "Additional attributes";
    std::vector<StatsHudMetric> primaryMetrics;
    std::vector<StatsHudMetric> additionalMetrics;
};

class StatsHud
{
public:
    static std::string formatMetricValue(const StatsHudMetricValue& value)
    {
        if (const auto* number = std::get_if<int>(&value))
            return std::to_string(*number);

        if (const auto* text = std::get_if<std::string>(&value))
            return *text;

        const auto& progress = std::get<StatsHudProgressValue>(value);
        if (progress.maximum <= progress.minimum)
            return std::to_string(progress.value);

        return std::to_string(progress.value) + " / "
            + std::to_string(progress.maximum);
    }

    static std::vector<const StatsHudMetric*> visibleMetrics(
        const std::vector<StatsHudMetric>& metrics)
    {
        std::vector<const StatsHudMetric*> result;
        result.reserve(metrics.size());

        for (const auto& metric : metrics)
        {
            if (metric.visible)
                result.push_back(&metric);
        }

        std::stable_sort(
            result.begin(),
            result.end(),
            [](const StatsHudMetric* lhs, const StatsHudMetric* rhs)
            {
                return lhs->order < rhs->order;
            });
        return result;
    }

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

        const auto primary = visibleMetrics(data.primaryMetrics);
        const auto additional = visibleMetrics(data.additionalMetrics);
        if (primary.empty() && additional.empty())
        {
            SDL_RenderDebugText(
                renderer,
                static_cast<float>(bounds.x + 10),
                static_cast<float>(bounds.y + 34),
                data.characterName.empty()
                    ? "No character selected"
                    : "No stats available");
            return;
        }

        int y = bounds.y + 34;
        const int bottom = bounds.bottom() - 4;
        constexpr int rowHeight = 18;

        const auto drawSection = [&](std::string_view title,
                                     const std::vector<const StatsHudMetric*>& metrics)
        {
            if (metrics.empty() || y + rowHeight > bottom)
                return;

            SDL_SetRenderDrawColor(renderer, 170, 190, 214, 255);
            const std::string sectionTitle(title);
            SDL_RenderDebugText(
                renderer, static_cast<float>(bounds.x + 10),
                static_cast<float>(y), sectionTitle.c_str());
            y += rowHeight;

            SDL_SetRenderDrawColor(renderer, 225, 230, 238, 255);
            for (const auto* metric : metrics)
            {
                if (y + rowHeight > bottom)
                    break;

                const std::string line = metric->label + ": "
                    + formatMetricValue(metric->value);
                SDL_RenderDebugText(
                    renderer,
                    static_cast<float>(bounds.x + 10),
                    static_cast<float>(y),
                    line.c_str());
                y += rowHeight;
            }
        };

        drawSection(data.primarySectionTitle, primary);
        drawSection(data.additionalSectionTitle, additional);
    }
};
