#pragma once

#include "../Layout/GameScreenLayout.h"

#include <SDL3/SDL.h>

#include <functional>
#include <string_view>

// Presentation requests text drawing without depending on a concrete platform renderer.
using PresentationTextDrawer = std::function<void(
    const ScreenRect& bounds,
    std::string_view text,
    SDL_Color color)>;
