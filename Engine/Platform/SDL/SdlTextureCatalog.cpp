#include "SdlTextureCatalog.h"

#include <cctype>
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

std::optional<std::filesystem::path> SdlTextureCatalog::assetPath(
    const std::filesystem::path& root,
    std::string_view id)
{
    if (root.empty() || id.empty())
        return std::nullopt;

    for (const unsigned char character : id)
    {
        if (!(std::isalnum(character) || character == '_' || character == '-'))
            return std::nullopt;
    }

    return root / (std::string(id) + ".bmp");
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

    const auto path = assetPath(m_root, id);
    if (!path)
    {
        m_missing.insert(key);
        return nullptr;
    }

    const auto nativePath = path->string();
    SDL_Surface* surface = SDL_LoadBMP(nativePath.c_str());
    if (!surface)
    {
        m_missing.insert(key);
        return nullptr;
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(m_renderer, surface);
    SDL_DestroySurface(surface);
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
}
