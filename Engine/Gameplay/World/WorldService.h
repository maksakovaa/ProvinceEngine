#pragma once

#include "IWorld.h"

class LocationCatalog;
#include "../../Core/GameState/GameState.h"

class WorldService final : public IWorld
{
public:
    explicit WorldService(WorldState& state) noexcept;

    // When configured, only catalogued locations may become current.
    void setLocationCatalog(const LocationCatalog* catalog) noexcept;

    std::string_view currentLocationId() const noexcept override;
    bool setCurrentLocationId(std::string_view locationId) override;

private:
    WorldState& m_state;
    const LocationCatalog* m_locationCatalog = nullptr;
};
