#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class SdlTextureCatalog
{
public:
    explicit SdlTextureCatalog(SDL_Renderer* renderer = nullptr) noexcept;
    ~SdlTextureCatalog();

    SdlTextureCatalog(const SdlTextureCatalog&) = delete;
    SdlTextureCatalog& operator=(const SdlTextureCatalog&) = delete;

    void setRenderer(SDL_Renderer* renderer) noexcept;
    void setRoot(std::filesystem::path root);
    SDL_Texture* find(std::string_view id);
    void clear() noexcept;

    static std::optional<SDL_Rect> sourceBounds(std::string_view id);
    static std::optional<std::filesystem::path> assetPath(
        const std::filesystem::path& root,
        std::string_view id);

private:
    SDL_Renderer* m_renderer = nullptr;
    std::filesystem::path m_root;
    std::unordered_map<std::string, SDL_Texture*> m_textures;
    std::unordered_set<std::string> m_missing;
    SDL_Surface* m_atlasSurface = nullptr;
    std::vector<unsigned char> m_atlasPixels;
};
