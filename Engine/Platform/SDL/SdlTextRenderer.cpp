#include "SdlTextRenderer.h"

#include <algorithm>
#include <string>

SdlTextRenderer::~SdlTextRenderer()
{
    shutdown();
}

bool SdlTextRenderer::initialize(
    const std::filesystem::path& fontPath,
    int pointSize)
{
    shutdown();
    if (fontPath.empty() || pointSize <= 0)
        return false;

    if (!TTF_Init())
        return false;
    m_ttfInitialized = true;

    const auto utf8Path = fontPath.u8string();
    m_font = TTF_OpenFont(
        reinterpret_cast<const char*>(utf8Path.c_str()),
        static_cast<float>(pointSize));
    if (!m_font)
    {
        shutdown();
        return false;
    }
    return true;
}

void SdlTextRenderer::shutdown() noexcept
{
    if (m_font)
    {
        TTF_CloseFont(m_font);
        m_font = nullptr;
    }
    if (m_ttfInitialized)
    {
        TTF_Quit();
        m_ttfInitialized = false;
    }
}

bool SdlTextRenderer::isReady() const noexcept
{
    return m_font != nullptr;
}

void SdlTextRenderer::drawWrapped(
    SDL_Renderer* renderer,
    std::string_view text,
    const SDL_FRect& bounds,
    SDL_Color color) const
{
    if (!renderer || !m_font || text.empty()
        || bounds.w <= 0.0f || bounds.h <= 0.0f)
        return;

    const auto contentWidth = static_cast<int>(std::max(1.0f, bounds.w));
    const std::string utf8(text);
    SDL_Surface* surface = TTF_RenderText_Blended_Wrapped(
        m_font, utf8.c_str(), utf8.size(), color, static_cast<int>(contentWidth));
    if (!surface)
        return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (texture)
    {
        const SDL_Rect clip{
            static_cast<int>(bounds.x),
            static_cast<int>(bounds.y),
            static_cast<int>(bounds.w),
            static_cast<int>(bounds.h)
        };
        SDL_SetRenderClipRect(renderer, &clip);
        const SDL_FRect destination{
            bounds.x, bounds.y,
            static_cast<float>(surface->w),
            static_cast<float>(surface->h)
        };
        SDL_RenderTexture(renderer, texture, nullptr, &destination);
        SDL_SetRenderClipRect(renderer, nullptr);
        SDL_DestroyTexture(texture);
    }
    SDL_DestroySurface(surface);
}
