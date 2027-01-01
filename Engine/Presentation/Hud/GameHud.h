#pragma once

#include "../Layout/GameScreenLayout.h"

#include <SDL3/SDL.h>

#include <string>

struct GameHudViewData
{
    int dayNumber = 1;
    int minuteOfDay = 0;
    std::string location;
};

class GameHud
{
public:
    static void render(
        SDL_Renderer* renderer,
        const ScreenRect& bounds,
        const GameHudViewData& data)
    {
        if (!renderer || bounds.width < 8 || bounds.height < 8)
            return;

        const int minutes = ((data.minuteOfDay % 1440) + 1440) % 1440;
        const int hours = minutes / 60;
        const int minute = minutes % 60;

        const auto timeText = twoDigits(hours) + ":" + twoDigits(minute);
        const auto dayText = "Day " + std::to_string(data.dayNumber)
            + "  " + timeText;
        const auto locationText = data.location.empty()
            ? std::string("Location: -")
            : std::string("Location: ") + data.location;

        SDL_SetRenderDrawColor(renderer, 225, 230, 238, 255);
        SDL_RenderDebugText(
            renderer,
            static_cast<float>(bounds.x + 10),
            static_cast<float>(bounds.y + 10),
            dayText.c_str());

        SDL_RenderDebugText(
            renderer,
            static_cast<float>(bounds.x + 10),
            static_cast<float>(bounds.y + 34),
            locationText.c_str());
    }

private:
    static std::string twoDigits(int value)
    {
        return value < 10 ? "0" + std::to_string(value) : std::to_string(value);
    }
};
