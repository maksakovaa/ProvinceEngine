#include "SdlTextureCatalog.h"

#include <SDL3_image/SDL_image.h>

#include <string>
#include <utility>


SdlTextureCatalog::SdlTextureCatalog(SDL_Renderer* renderer) noexcept
    : m_renderer(renderer)
{
}

SdlTextureCatalog::~SdlTextureCatalog()
{
    clear();
}

void SdlTextureCatalog::setRenderer(SDL_Renderer* renderer) noexcept
{
    if (m_renderer == renderer)
        return;
    clear();
    m_renderer = renderer;
}

void SdlTextureCatalog::setRoot(std::filesystem::path root)
{
    if (m_root == root)
        return;
    clear();
    m_root = std::move(root);
}

std::optional<SDL_Rect> SdlTextureCatalog::sourceBounds(std::string_view id)
{
    static const std::unordered_map<std::string_view, int> tiles{
        {"dress_dirty", 0}, {"dress_casual", 1}, {"dress_evening", 2},
        {"dress_jeans", 3}, {"dress_office", 4}, {"dress_sundress", 5},
        {"dress_school", 6}, {"dress_skirt", 7}, {"dress_sportswear", 8},
        {"dress_swimsuit", 9}, {"dress_waitress", 10}, {"dress", 1}
    };
    const auto found = tiles.find(id);
    if (found == tiles.end())
        return std::nullopt;
    return SDL_Rect{(found->second % 4) * 32, (found->second / 4) * 32, 32, 32};
}

std::optional<std::filesystem::path> SdlTextureCatalog::assetPath(
    const std::filesystem::path& root,
    std::string_view id)
{
    if (root.empty() || !sourceBounds(id))
        return std::nullopt;
    return root / "character_statuses.png";
}

SDL_Texture* SdlTextureCatalog::find(std::string_view id)
{
    if (!m_renderer)
        return nullptr;

    const std::string key(id);
    if (const auto found = m_textures.find(key); found != m_textures.end())
        return found->second;
    if (m_missing.contains(key))
        return nullptr;

    const auto bounds = sourceBounds(id);
    const auto path = assetPath(m_root, id);
    if (!bounds || !path)
    {
        m_missing.insert(key);
        return nullptr;
    }

    if (!m_atlasSurface)
    {
        const auto utf8Path = path->u8string();
        SDL_Surface* loadedSurface = IMG_Load(
            reinterpret_cast<const char*>(utf8Path.c_str()));
        if (!loadedSurface)
        {
            m_missing.insert(key);
            return nullptr;
        }

        if (loadedSurface->w != 128 || loadedSurface->h != 96)
        {
            SDL_DestroySurface(loadedSurface);
            m_missing.insert(key);
            return nullptr;
        }

        m_atlasSurface = SDL_ConvertSurface(
            loadedSurface, SDL_PIXELFORMAT_RGBA32);
        SDL_DestroySurface(loadedSurface);
        if (!m_atlasSurface)
        {
            m_missing.insert(key);
            return nullptr;
        }
    }

    SDL_Surface* iconSurface = SDL_CreateSurface(32, 32, SDL_PIXELFORMAT_RGBA32);
    if (!iconSurface)
    {
        m_missing.insert(key);
        return nullptr;
    }
    if (!SDL_BlitSurface(m_atlasSurface, &*bounds, iconSurface, nullptr))
    {
        SDL_DestroySurface(iconSurface);
        m_missing.insert(key);
        return nullptr;
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(m_renderer, iconSurface);
    SDL_DestroySurface(iconSurface);
    if (!texture)
    {
        m_missing.insert(key);
        return nullptr;
    }

    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
    m_textures.emplace(key, texture);
    return texture;
}

void SdlTextureCatalog::clear() noexcept
{
    for (auto& [id, texture] : m_textures)
    {
        (void)id;
        SDL_DestroyTexture(texture);
    }
    m_textures.clear();
    m_missing.clear();
    if (m_atlasSurface)
    {
        SDL_DestroySurface(m_atlasSurface);
        m_atlasSurface = nullptr;
    }
}
