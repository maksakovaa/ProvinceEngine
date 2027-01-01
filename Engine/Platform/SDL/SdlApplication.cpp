#include "SdlApplication.h"

SdlApplication::~SdlApplication()
{
    shutdown();
}

bool SdlApplication::initialize(
    const char* title,
    int width,
    int height)
{
    if (m_initialized)
        return true;

    if (!SDL_Init(SDL_INIT_VIDEO))
        return false;

    m_window = SDL_CreateWindow(
        title,
        width,
        height,
        SDL_WINDOW_RESIZABLE
    );

    if (!m_window)
    {
        SDL_Quit();
        return false;
    }

    m_renderer = SDL_CreateRenderer(m_window, nullptr);
    if (!m_renderer)
    {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
        SDL_Quit();
        return false;
    }

    m_initialized = true;
    return true;
}

void SdlApplication::shutdown()
{
    if (m_renderer)
    {
        SDL_DestroyRenderer(m_renderer);
        m_renderer = nullptr;
    }

    if (m_window)
    {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }

    if (m_initialized)
    {
        SDL_Quit();
        m_initialized = false;
    }
}

SDL_Window* SdlApplication::window() const
{
    return m_window;
}

SDL_Renderer* SdlApplication::renderer() const
{
    return m_renderer;
}

bool SdlApplication::isInitialized() const
{
    return m_initialized;
}