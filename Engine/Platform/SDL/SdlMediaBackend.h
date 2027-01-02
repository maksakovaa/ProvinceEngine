#pragma once

#include "Engine/Resources/Media/IMediaBackend.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <filesystem>
#include <string>
#include <unordered_map>

class SdlMediaBackend final : public IMediaBackend
{
public:
    explicit SdlMediaBackend(
        SDL_Renderer* renderer = nullptr,
        std::filesystem::path assetRoot = {});
    ~SdlMediaBackend() override;

    SdlMediaBackend(const SdlMediaBackend&) = delete;
    SdlMediaBackend& operator=(const SdlMediaBackend&) = delete;

    void setRenderer(SDL_Renderer* renderer) noexcept;
    void setAssetRoot(std::filesystem::path root);

    MediaBackendHandle request(const MediaDefinition& definition) override;
    MediaLoadState state(MediaBackendHandle handle) const noexcept override;
    void release(MediaBackendHandle handle) noexcept override;

    SDL_Texture* texture(MediaBackendHandle handle) const noexcept;
    const std::string& lastError() const noexcept;
    std::size_t activeTextureCount() const noexcept;
    void clear() noexcept;

    static bool isSafeRelativePath(const std::filesystem::path& path) noexcept;

private:
    SDL_Renderer* m_renderer = nullptr;
    std::filesystem::path m_assetRoot;
    std::unordered_map<MediaBackendHandle, SDL_Texture*> m_textures;
    MediaBackendHandle m_nextHandle = 1;
    std::string m_lastError;
};
