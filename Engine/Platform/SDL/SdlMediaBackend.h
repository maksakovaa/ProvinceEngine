#pragma once

#include "Engine/Resources/Media/IMediaBackend.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include "SdlVideoDecoder.h"
#include "SdlVideoDecoder.h"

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
    SDL_Texture* texture(MediaBackendHandle handle, std::uint64_t elapsedMilliseconds) const noexcept;
    const std::string& lastError() const noexcept;
    std::size_t activeTextureCount() const noexcept;
    void updateVideos() noexcept;
    void clear() noexcept;

    static bool isSafeRelativePath(const std::filesystem::path& path) noexcept;

private:
    SDL_Renderer* m_renderer = nullptr;
    std::filesystem::path m_assetRoot;
    struct AnimationResource
    {
        std::vector<SDL_Texture*> frames;
        std::vector<std::uint64_t> frameDurationsMs;
        std::uint64_t totalDurationMs = 0;
        std::uint64_t startedAtMs = 0;
    };

    std::unordered_map<MediaBackendHandle, SDL_Texture*> m_textures;
    std::unordered_map<MediaBackendHandle, AnimationResource> m_animations;
    std::unordered_map<MediaBackendHandle, std::unique_ptr<SdlVideoDecoder>> m_videos;
    MediaBackendHandle m_nextHandle = 1;
    std::string m_lastError;
};
