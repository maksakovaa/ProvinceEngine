#pragma once

#include "IWorld.h"
#include "LocationRegistry.h"

#include "../../Core/GameState/GameState.h"

#include <vector>

class GameContext;

class WorldService final : public IWorld
{
public:
    explicit WorldService(WorldState& state) noexcept;

    bool setLocationRuntime(
        LocationRegistry* registry, GameContext* context);

    std::string_view currentLocationId() const noexcept override;
    bool setCurrentLocationId(std::string_view locationId) override;
    const std::vector<MediaHandle>& currentLocationMedia() const noexcept;
    LocationMediaLayout currentLocationMediaLayout() const noexcept;
    void shutdown() noexcept;

private:
    WorldState& m_state;
    LocationRegistry* m_locationRegistry = nullptr;
    GameContext* m_context = nullptr;
    Location* m_currentLocation = nullptr;
};
