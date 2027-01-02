#pragma once

#include "MediaTypes.h"

#include <string_view>

class IMediaLoader
{
public:
    virtual ~IMediaLoader() = default;

    // Requests a resource by logical ID. The returned handle remains stable
    // until release() is called; loading may complete asynchronously.
    virtual MediaHandle request(std::string_view mediaId, MediaType expectedType) = 0;
    virtual MediaLoadState state(MediaHandle handle) const noexcept = 0;
    virtual void release(MediaHandle handle) noexcept = 0;
};
