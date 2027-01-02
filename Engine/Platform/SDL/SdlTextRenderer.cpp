#include "SdlTextRenderer.h"

#include <algorithm>
#include <array>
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

    static constexpr std::array<const char*, 6> fileNames{
        "Lorenzo Sans Regular.ttf",
        "Lorenzo Sans Medium.ttf",
        "Lorenzo Sans Bold.ttf",
        "Lorenzo Sans Italic.ttf",
        "Lorenzo Sans Medium Italic.ttf",
        "Lorenzo Sans Bold Italic.ttf"
    };

    const auto directory = fontPath.parent_path();
    for (std::size_t i = 0; i < fileNames.size(); ++i)
    {
        const auto path = directory / fileNames[i];
        const auto utf8Path = path.u8string();
        m_fonts[i] = TTF_OpenFont(
            reinterpret_cast<const char*>(utf8Path.c_str()),
            static_cast<float>(pointSize));
        if (!m_fonts[i])
        {
            shutdown();
            return false;
        }
    }

    return true;
}

void SdlTextRenderer::shutdown() noexcept
{
    for (auto*& font : m_fonts)
    {
        if (font)
        {
            TTF_CloseFont(font);
            font = nullptr;
        }
    }
    if (m_ttfInitialized)
    {
        TTF_Quit();
        m_ttfInitialized = false;
    }
}

bool SdlTextRenderer::isReady() const noexcept
{
    return m_fonts[styleIndex(PresentationTextStyle::Regular)] != nullptr;
}

PresentationTextSize SdlTextRenderer::measureWrapped(
    std::string_view text,
    int maxWidth,
    PresentationTextStyle style) const
{
    if (text.empty() || maxWidth <= 0)
        return {};

    const auto index = styleIndex(style);
    auto* font = index < m_fonts.size()
        ? m_fonts[index]
        : m_fonts[styleIndex(PresentationTextStyle::Regular)];
    if (!font)
        return {};

    const std::string utf8(text);
    int measuredWidth = 0;
    int measuredHeight = 0;
    if (!TTF_GetStringSizeWrapped(
            font, utf8.c_str(), utf8.size(), maxWidth,
            &measuredWidth, &measuredHeight))
        return {};

    return {
        std::clamp(measuredWidth, 0, maxWidth),
        std::max(0, measuredHeight)
    };
}

void SdlTextRenderer::drawWrapped(
    SDL_Renderer* renderer,
    std::string_view text,
    const SDL_FRect& bounds,
    SDL_Color color,
    PresentationTextStyle style) const
{
    drawWrappedClipped(renderer, text, bounds, bounds, color, style);
}

void SdlTextRenderer::drawWrappedClipped(
    SDL_Renderer* renderer,
    std::string_view text,
    const SDL_FRect& bounds,
    const SDL_FRect& clipBounds,
    SDL_Color color,
    PresentationTextStyle style) const
{
    const auto index = styleIndex(style);
    auto* font = index < m_fonts.size()
        ? m_fonts[index]
        : m_fonts[styleIndex(PresentationTextStyle::Regular)];

    if (!renderer || !font || text.empty()
        || bounds.w <= 0.0f || bounds.h <= 0.0f
        || clipBounds.w <= 0.0f || clipBounds.h <= 0.0f)
        return;

    const auto contentWidth = static_cast<int>(std::max(1.0f, bounds.w));
    const std::string utf8(text);
    SDL_Surface* surface = TTF_RenderText_Blended_Wrapped(
        font, utf8.c_str(), utf8.size(), color, static_cast<int>(contentWidth));
    if (!surface)
        return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (texture)
    {
        const SDL_Rect clip{
            static_cast<int>(clipBounds.x),
            static_cast<int>(clipBounds.y),
            static_cast<int>(clipBounds.w),
            static_cast<int>(clipBounds.h)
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
