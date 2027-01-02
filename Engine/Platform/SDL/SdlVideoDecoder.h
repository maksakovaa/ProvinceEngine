#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>
#include <string>

class SdlVideoDecoder
{
public:
    explicit SdlVideoDecoder(SDL_Renderer* renderer);
    ~SdlVideoDecoder();

    SdlVideoDecoder(const SdlVideoDecoder&) = delete;
    SdlVideoDecoder& operator=(const SdlVideoDecoder&) = delete;

    bool open(const std::filesystem::path& path);
    void update() noexcept;
    SDL_Texture* texture() const noexcept;
    const std::string& lastError() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
