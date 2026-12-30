#pragma once

#include <SDL3/SDL.h>

class SdlApplication
{
public:
    SdlApplication() = default;
    ~SdlApplication();

    SdlApplication(const SdlApplication&) = delete;
    SdlApplication& operator=(const SdlApplication&) = delete;

    bool initialize(
        const char* title,
        int width,
        int height
    );

    void shutdown();

    SDL_Window* window() const;

    bool isInitialized() const;

private:
    SDL_Window* m_window = nullptr;
    bool m_initialized = false;
};