#include "SdlTextureCatalog.h"

#include <zlib.h>

#include <array>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <utility>
#include <vector>

namespace
{
std::uint32_t readBigEndian32(const unsigned char* bytes)
{
    return (static_cast<std::uint32_t>(bytes[0]) << 24)
        | (static_cast<std::uint32_t>(bytes[1]) << 16)
        | (static_cast<std::uint32_t>(bytes[2]) << 8)
        | static_cast<std::uint32_t>(bytes[3]);
}

bool decodePng(const std::filesystem::path& path, int& width, int& height,
               std::vector<unsigned char>& rgba)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;

    const std::vector<unsigned char> bytes(
        std::istreambuf_iterator<char>(input), {});
    constexpr std::array<unsigned char, 8> signature{
        137, 80, 78, 71, 13, 10, 26, 10
    };
    if (bytes.size() < signature.size()
        || !std::equal(signature.begin(), signature.end(), bytes.begin()))
        return false;

    std::vector<unsigned char> compressed;
    std::vector<unsigned char> palette;
    std::vector<unsigned char> paletteAlpha;
    unsigned char bitDepth = 0;
    unsigned char colorType = 0;
    bool hasHeader = false;
    bool hasEnd = false;

    for (std::size_t offset = 8; offset + 12 <= bytes.size();)
    {
        const auto length = readBigEndian32(bytes.data() + offset);
        offset += 4;
        if (length > bytes.size() - offset - 8)
            return false;

        const auto* type = bytes.data() + offset;
        offset += 4;
        const auto* data = bytes.data() + offset;
        offset += static_cast<std::size_t>(length) + 4; // chunk data and CRC

        if (type[0] == 'I' && type[1] == 'H' && type[2] == 'D' && type[3] == 'R')
        {
            if (length != 13)
                return false;
            const auto w = readBigEndian32(data);
            const auto h = readBigEndian32(data + 4);
            if (w == 0 || h == 0
                || w > static_cast<std::uint32_t>(std::numeric_limits<int>::max())
                || h > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
                return false;
            width = static_cast<int>(w);
            height = static_cast<int>(h);
            bitDepth = data[8];
            colorType = data[9];
            if (bitDepth != 8 || data[10] != 0 || data[11] != 0 || data[12] != 0)
                return false;
            hasHeader = true;
        }
        else if (type[0] == 'P' && type[1] == 'L' && type[2] == 'T' && type[3] == 'E')
        {
            palette.assign(data, data + length);
        }
        else if (type[0] == 't' && type[1] == 'R' && type[2] == 'N' && type[3] == 'S')
        {
            paletteAlpha.assign(data, data + length);
        }
        else if (type[0] == 'I' && type[1] == 'D' && type[2] == 'A' && type[3] == 'T')
        {
            compressed.insert(compressed.end(), data, data + length);
        }
        else if (type[0] == 'I' && type[1] == 'E' && type[2] == 'N' && type[3] == 'D')
        {
            hasEnd = true;
            break;
        }
    }

    if (!hasHeader || !hasEnd || compressed.empty())
        return false;

    int channels = 0;
    switch (colorType)
    {
    case 0: channels = 1; break; // grayscale
    case 2: channels = 3; break; // RGB
    case 3: channels = 1; break; // indexed
    case 4: channels = 2; break; // grayscale + alpha
    case 6: channels = 4; break; // RGBA
    default: return false;
    }
    if (colorType == 3 && (palette.empty() || palette.size() % 3 != 0))
        return false;

    const auto rowBytes = static_cast<std::size_t>(width) * channels;
    if (rowBytes / static_cast<std::size_t>(channels) != static_cast<std::size_t>(width)
        || static_cast<std::size_t>(height) >
            std::numeric_limits<std::size_t>::max() / (rowBytes + 1))
        return false;

    const auto decodedSize = (rowBytes + 1) * static_cast<std::size_t>(height);
    std::vector<unsigned char> filtered(decodedSize);
    uLongf outputSize = static_cast<uLongf>(filtered.size());
    if (uncompress(filtered.data(), &outputSize, compressed.data(),
                   static_cast<uLong>(compressed.size())) != Z_OK
        || outputSize != filtered.size())
        return false;

    std::vector<unsigned char> scanlines(rowBytes * static_cast<std::size_t>(height));
    for (int y = 0; y < height; ++y)
    {
        const auto sourceOffset = static_cast<std::size_t>(y) * (rowBytes + 1);
        const auto targetOffset = static_cast<std::size_t>(y) * rowBytes;
        const auto filter = filtered[sourceOffset];
        if (filter > 4)
            return false;

        for (std::size_t x = 0; x < rowBytes; ++x)
        {
            const int raw = filtered[sourceOffset + 1 + x];
            const int left = x >= static_cast<std::size_t>(channels)
                ? scanlines[targetOffset + x - channels] : 0;
            const int above = y > 0
                ? scanlines[targetOffset + x - rowBytes] : 0;
            const int upperLeft = y > 0 && x >= static_cast<std::size_t>(channels)
                ? scanlines[targetOffset + x - rowBytes - channels] : 0;

            int predictor = 0;
            if (filter == 1) predictor = left;
            else if (filter == 2) predictor = above;
            else if (filter == 3) predictor = (left + above) / 2;
            else if (filter == 4)
            {
                const int p = left + above - upperLeft;
                const int pa = std::abs(p - left);
                const int pb = std::abs(p - above);
                const int pc = std::abs(p - upperLeft);
                predictor = pa <= pb && pa <= pc ? left : (pb <= pc ? above : upperLeft);
            }
            scanlines[targetOffset + x] = static_cast<unsigned char>((raw + predictor) & 0xff);
        }
    }

    const auto pixelCount = static_cast<std::size_t>(width)
        * static_cast<std::size_t>(height);
    if (pixelCount > std::numeric_limits<std::size_t>::max() / 4)
        return false;
    rgba.resize(pixelCount * 4);
    for (std::size_t pixel = 0; pixel < static_cast<std::size_t>(width) * height; ++pixel)
    {
        const auto source = pixel * channels;
        const auto target = pixel * 4;
        unsigned char red = 0, green = 0, blue = 0, alpha = 255;
        if (colorType == 0)
            red = green = blue = scanlines[source];
        else if (colorType == 2)
        {
            red = scanlines[source]; green = scanlines[source + 1];
            blue = scanlines[source + 2];
        }
        else if (colorType == 3)
        {
            const auto index = static_cast<std::size_t>(scanlines[source]);
            if (index >= palette.size() / 3)
                return false;
            red = palette[index * 3]; green = palette[index * 3 + 1];
            blue = palette[index * 3 + 2];
            if (index < paletteAlpha.size())
                alpha = paletteAlpha[index];
        }
        else if (colorType == 4)
        {
            red = green = blue = scanlines[source];
            alpha = scanlines[source + 1];
        }
        else
        {
            red = scanlines[source]; green = scanlines[source + 1];
            blue = scanlines[source + 2]; alpha = scanlines[source + 3];
        }
        rgba[target] = red; rgba[target + 1] = green;
        rgba[target + 2] = blue; rgba[target + 3] = alpha;
    }
    return true;
}
}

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
        int width = 0;
        int height = 0;
        if (!decodePng(*path, width, height, m_atlasPixels)
            || width != 128 || height != 96)
        {
            m_atlasPixels.clear();
            m_missing.insert(key);
            return nullptr;
        }
        m_atlasSurface = SDL_CreateSurfaceFrom(
            width, height, SDL_PIXELFORMAT_RGBA32, m_atlasPixels.data(), width * 4);
        if (!m_atlasSurface)
        {
            m_atlasPixels.clear();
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
    m_atlasPixels.clear();
}
