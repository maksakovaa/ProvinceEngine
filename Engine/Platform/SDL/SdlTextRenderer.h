#pragma once

#include "../../Presentation/Hud/PresentationTextStyle.h"
#include "../../Presentation/Hud/TextMeasureCallback.h"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <array>
#include <filesystem>
#include <string_view>

class SdlTextRenderer
{
public:
    SdlTextRenderer() = default;
    ~SdlTextRenderer();

    SdlTextRenderer(const SdlTextRenderer&) = delete;
    SdlTextRenderer& operator=(const SdlTextRenderer&) = delete;

    bool initialize(const std::filesystem::path& fontPath, int pointSize);
    void shutdown() noexcept;
    bool isReady() const noexcept;

    void drawWrapped(
        SDL_Renderer* renderer,
        std::string_view text,
        const SDL_FRect& bounds,
        SDL_Color color = {245, 247, 250, 255},
        PresentationTextStyle style = PresentationTextStyle::Regular) const;

    void drawWrappedClipped(
        SDL_Renderer* renderer,
        std::string_view text,
        const SDL_FRect& bounds,
        const SDL_FRect& clipBounds,
        SDL_Color color = {245, 247, 250, 255},
        PresentationTextStyle style = PresentationTextStyle::Regular) const;

    PresentationTextSize measureWrapped(
        std::string_view text,
        int maxWidth,
        PresentationTextStyle style = PresentationTextStyle::Regular) const;

private:
    static constexpr std::size_t styleIndex(PresentationTextStyle style) noexcept
    {
        return static_cast<std::size_t>(style);
    }

    std::array<TTF_Font*, 6> m_fonts{};
    bool m_ttfInitialized = false;
};
