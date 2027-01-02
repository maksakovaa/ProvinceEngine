#pragma once

#include "../Layout/GameScreenLayout.h"
#include "TextDrawCallback.h"

#include <SDL3/SDL.h>

#include <algorithm>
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
        const ScreenRect& bounds,
        const GameHudViewData& data,
        const PresentationTextDrawer& drawText)
    {
        if (!drawText || bounds.width < 8 || bounds.height < 8)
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

        drawText(
            {bounds.x + 10, bounds.y + 8, bounds.width - 20, 22},
            dayText,
            {225, 230, 238, 255},
            PresentationTextStyle::Medium);
        drawText(
            {bounds.x + 10, bounds.y + 32, bounds.width - 20,
             std::max(0, bounds.height - 36)},
            locationText,
            {225, 230, 238, 255});
    }

private:
    static std::string twoDigits(int value)
    {
        return value < 10 ? "0" + std::to_string(value) : std::to_string(value);
    }
};
