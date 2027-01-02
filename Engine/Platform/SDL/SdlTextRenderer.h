#pragma once

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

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

    // Draws UTF-8 text with word wrapping, clipped to the supplied rectangle.
    void drawWrapped(
        SDL_Renderer* renderer,
        std::string_view text,
        const SDL_FRect& bounds,
        SDL_Color color = {245, 247, 250, 255}) const;

private:
    TTF_Font* m_font = nullptr;
    bool m_ttfInitialized = false;
};
