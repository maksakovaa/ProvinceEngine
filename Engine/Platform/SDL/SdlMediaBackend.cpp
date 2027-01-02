#include "SdlMediaBackend.h"

#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <limits>
#include <utility>
#include <memory>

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
    const char* path = reinterpret_cast<const char*>(utf8Path.c_str());

    if (definition.type == MediaType::Image)
    {
        SDL_Texture* loaded = IMG_LoadTexture(m_renderer, path);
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

    if (definition.type == MediaType::Video)
    {
        auto decoder = std::make_unique<SdlVideoDecoder>(m_renderer);
        if (!decoder->open(fullPath))
        {
            m_lastError = decoder->lastError();
            return 0;
        }
        if (m_nextHandle == 0
            || m_nextHandle == std::numeric_limits<MediaBackendHandle>::max())
        {
            m_lastError = "SDL media handle space is exhausted";
            return 0;
        }
        const auto handle = m_nextHandle++;
        m_videos.emplace(handle, std::move(decoder));
        return handle;
    }

    if (definition.type != MediaType::Animation)
    {
        m_lastError = "Unsupported media type";
        return 0;
    }

    IMG_Animation* decoded = IMG_LoadAnimation(path);
    if (!decoded)
    {
        m_lastError = SDL_GetError();
        if (m_lastError.empty())
            m_lastError = "Unable to decode animated image";
        return 0;
    }

    if (decoded->count <= 0 || !decoded->frames || !decoded->delays)
    {
        IMG_FreeAnimation(decoded);
        m_lastError = "Animated image contains no usable frames";
        return 0;
    }

    const int frameCount = decoded->count;
    AnimationResource resource;
    resource.frames.reserve(static_cast<std::size_t>(frameCount));
    resource.frameDurationsMs.reserve(static_cast<std::size_t>(frameCount));

    for (int index = 0; index < frameCount; ++index)
    {
        SDL_Surface* frame = decoded->frames[index];
        if (!frame)
        {
            m_lastError = "Animated image contains an empty frame";
            break;
        }

        SDL_Texture* texture = SDL_CreateTextureFromSurface(m_renderer, frame);
        if (!texture)
        {
            m_lastError = SDL_GetError();
            if (m_lastError.empty())
                m_lastError = "Unable to create animation frame texture";
            break;
        }

        const auto delay = static_cast<std::uint64_t>(
            std::max(1, decoded->delays[index]));
        resource.frames.push_back(texture);
        resource.frameDurationsMs.push_back(delay);
        resource.totalDurationMs += delay;
    }

    IMG_FreeAnimation(decoded);

    if (resource.frames.size() != static_cast<std::size_t>(frameCount)
        || resource.totalDurationMs == 0)
    {
        for (auto* frame : resource.frames)
            SDL_DestroyTexture(frame);
        if (m_lastError.empty())
            m_lastError = "Animated image could not be fully decoded";
        return 0;
    }

    if (m_nextHandle == 0
        || m_nextHandle == std::numeric_limits<MediaBackendHandle>::max())
    {
        for (auto* frame : resource.frames)
            SDL_DestroyTexture(frame);
        m_lastError = "SDL media handle space is exhausted";
        return 0;
    }

    resource.startedAtMs = SDL_GetTicks();
    const MediaBackendHandle handle = m_nextHandle++;
    m_animations.emplace(handle, std::move(resource));
    return handle;
}

MediaLoadState SdlMediaBackend::state(MediaBackendHandle handle) const noexcept
{
    return m_textures.contains(handle) || m_animations.contains(handle) || m_videos.contains(handle)
        ? MediaLoadState::Ready : MediaLoadState::Unknown;
}

void SdlMediaBackend::release(MediaBackendHandle handle) noexcept
{
    const auto image = m_textures.find(handle);
    if (image != m_textures.end())
    {
        SDL_DestroyTexture(image->second);
        m_textures.erase(image);
        return;
    }

    const auto video = m_videos.find(handle);
    if (video != m_videos.end()) { m_videos.erase(video); return; }

    const auto animation = m_animations.find(handle);
    if (animation == m_animations.end())
        return;

    for (auto* frame : animation->second.frames)
        SDL_DestroyTexture(frame);
    m_animations.erase(animation);
}

SDL_Texture* SdlMediaBackend::texture(MediaBackendHandle handle) const noexcept
{
    const auto image = m_textures.find(handle);
    if (image != m_textures.end())
        return image->second;

    const auto video = m_videos.find(handle);
    if (video != m_videos.end())
        return video->second->texture();

    const auto animation = m_animations.find(handle);
    if (animation == m_animations.end())
        return nullptr;

    const auto now = SDL_GetTicks();
    const auto elapsed = now >= animation->second.startedAtMs
        ? now - animation->second.startedAtMs : 0;
    return texture(handle, elapsed);
}

SDL_Texture* SdlMediaBackend::texture(
    MediaBackendHandle handle,
    std::uint64_t elapsedMilliseconds) const noexcept
{
    const auto image = m_textures.find(handle);
    if (image != m_textures.end())
        return image->second;

    const auto video = m_videos.find(handle);
    if (video != m_videos.end()) return video->second->texture();

    const auto found = m_animations.find(handle);
    if (found == m_animations.end() || found->second.frames.empty()
        || found->second.totalDurationMs == 0)
        return nullptr;

    const auto& animation = found->second;
    auto position = elapsedMilliseconds % animation.totalDurationMs;
    for (std::size_t index = 0; index < animation.frames.size(); ++index)
    {
        if (position < animation.frameDurationsMs[index])
            return animation.frames[index];
        position -= animation.frameDurationsMs[index];
    }

    return animation.frames.back();
}

const std::string& SdlMediaBackend::lastError() const noexcept
{
    return m_lastError;
}

std::size_t SdlMediaBackend::activeTextureCount() const noexcept
{
    std::size_t count = m_textures.size() + m_videos.size();
    for (const auto& [handle, animation] : m_animations)
    {
        (void)handle;
        count += animation.frames.size();
    }
    return count;
}

void SdlMediaBackend::updateVideos() noexcept
{
    for (auto& [handle, video] : m_videos) { (void)handle; video->update(); }
}

void SdlMediaBackend::clear() noexcept
{
    for (const auto& [handle, loaded] : m_textures)
    {
        (void)handle;
        SDL_DestroyTexture(loaded);
    }
    m_textures.clear();

    for (const auto& [handle, animation] : m_animations)
    {
        (void)handle;
        for (auto* frame : animation.frames)
            SDL_DestroyTexture(frame);
    }
    m_animations.clear();
    m_videos.clear();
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
