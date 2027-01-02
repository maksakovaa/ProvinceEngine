#include "SdlMediaBackend.h"

#include <SDL3_image/SDL_image.h>

#include <limits>
#include <utility>

SdlMediaBackend::SdlMediaBackend(
    SDL_Renderer* renderer,
    std::filesystem::path assetRoot)
    : m_renderer(renderer)
    , m_assetRoot(std::move(assetRoot))
{
}

SdlMediaBackend::~SdlMediaBackend()
{
    clear();
}

void SdlMediaBackend::setRenderer(SDL_Renderer* renderer) noexcept
{
    if (m_renderer == renderer)
        return;
    clear();
    m_renderer = renderer;
}

void SdlMediaBackend::setAssetRoot(std::filesystem::path root)
{
    if (m_assetRoot == root)
        return;
    clear();
    m_assetRoot = std::move(root);
}

MediaBackendHandle SdlMediaBackend::request(const MediaDefinition& definition)
{
    m_lastError.clear();

    if (definition.type != MediaType::Image)
    {
        m_lastError = "SDL media backend currently supports images only";
        return 0;
    }

    if (!m_renderer)
    {
        m_lastError = "SDL renderer is not configured";
        return 0;
    }

    std::u8string encodedPath;
    encodedPath.reserve(definition.path.size());
    for (const unsigned char character : definition.path)
        encodedPath.push_back(static_cast<char8_t>(character));

    const std::filesystem::path relativePath(encodedPath);
    if (m_assetRoot.empty() || !isSafeRelativePath(relativePath))
    {
        m_lastError = "Media path must be relative to a configured asset root";
        return 0;
    }

    const auto fullPath = m_assetRoot / relativePath;
    const auto utf8Path = fullPath.u8string();
    SDL_Texture* loaded = IMG_LoadTexture(
        m_renderer, reinterpret_cast<const char*>(utf8Path.c_str()));
    if (!loaded)
    {
        m_lastError = SDL_GetError();
        if (m_lastError.empty())
            m_lastError = "Unable to load image";
        return 0;
    }

    if (m_nextHandle == 0
        || m_nextHandle == std::numeric_limits<MediaBackendHandle>::max())
    {
        SDL_DestroyTexture(loaded);
        m_lastError = "SDL media handle space is exhausted";
        return 0;
    }

    const MediaBackendHandle handle = m_nextHandle++;
    m_textures.emplace(handle, loaded);
    return handle;
}

MediaLoadState SdlMediaBackend::state(MediaBackendHandle handle) const noexcept
{
    return m_textures.contains(handle)
        ? MediaLoadState::Ready
        : MediaLoadState::Unknown;
}

void SdlMediaBackend::release(MediaBackendHandle handle) noexcept
{
    const auto found = m_textures.find(handle);
    if (found == m_textures.end())
        return;

    SDL_DestroyTexture(found->second);
    m_textures.erase(found);
}

SDL_Texture* SdlMediaBackend::texture(MediaBackendHandle handle) const noexcept
{
    const auto found = m_textures.find(handle);
    return found == m_textures.end() ? nullptr : found->second;
}

const std::string& SdlMediaBackend::lastError() const noexcept
{
    return m_lastError;
}

std::size_t SdlMediaBackend::activeTextureCount() const noexcept
{
    return m_textures.size();
}

void SdlMediaBackend::clear() noexcept
{
    for (const auto& [handle, loaded] : m_textures)
    {
        (void)handle;
        SDL_DestroyTexture(loaded);
    }
    m_textures.clear();
}

bool SdlMediaBackend::isSafeRelativePath(
    const std::filesystem::path& path) noexcept
{
    if (path.empty() || path.is_absolute() || path.has_root_name()
        || path.has_root_directory())
        return false;

    const auto portablePath = path.generic_string();
    if (portablePath.find('\\') != std::string::npos
        || portablePath.find(':') != std::string::npos)
        return false;

    for (const auto& component : path)
    {
        if (component == "..")
            return false;
    }
    return true;
}
