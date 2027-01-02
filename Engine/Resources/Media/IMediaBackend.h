#pragma once

#include "MediaTypes.h"

#include <cstdint>

using MediaBackendHandle = std::uint64_t;

// Platform-specific resource operations. Implementations must marshal any
// renderer/GPU resource creation and destruction to the required main thread.
class IMediaBackend
{
public:
    virtual ~IMediaBackend() = default;

    virtual MediaBackendHandle request(const MediaDefinition& definition) = 0;
    virtual MediaLoadState state(MediaBackendHandle handle) const noexcept = 0;
    virtual void release(MediaBackendHandle handle) noexcept = 0;
};
