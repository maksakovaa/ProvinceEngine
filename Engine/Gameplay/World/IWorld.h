#pragma once

#include <string_view>

class IWorld
{
public:
    virtual ~IWorld() = default;

    virtual std::string_view currentLocationId() const noexcept = 0;
    virtual bool setCurrentLocationId(std::string_view locationId) = 0;
};
