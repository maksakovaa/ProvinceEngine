#pragma once

#include <cstdint>
#include <string>
#include <string_view>

using MediaId = std::string;

enum class MediaType
{
    Image,
    Video,
    Animation
};

enum class MediaLoadState
{
    Unknown,
    Queued,
    Loading,
    Ready,
    Failed
};

class MediaHandle final
{
public:
    constexpr MediaHandle() noexcept = default;
    explicit constexpr MediaHandle(std::uint64_t value) noexcept : m_value(value) {}

    constexpr std::uint64_t value() const noexcept { return m_value; }
    constexpr bool valid() const noexcept { return m_value != 0; }
    explicit constexpr operator bool() const noexcept { return valid(); }

    friend constexpr bool operator==(MediaHandle, MediaHandle) noexcept = default;

private:
    std::uint64_t m_value = 0;
};

struct MediaDefinition
{
    MediaId id;
    MediaType type = MediaType::Image;
    std::string path;
};
