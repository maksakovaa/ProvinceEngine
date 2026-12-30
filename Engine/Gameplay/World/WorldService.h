#pragma once

#include "IWorld.h"
#include "../../Core/GameState/GameState.h"

class WorldService final : public IWorld
{
public:
    explicit WorldService(WorldState& state) noexcept;

    std::string_view currentLocationId() const noexcept override;
    bool setCurrentLocationId(std::string_view locationId) override;

private:
    WorldState& m_state;
};
