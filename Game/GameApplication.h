#pragma once

#include "../Engine/Core/GameLoop/GameLoop.h"
#include "../Engine/Core/GameState/GameState.h"
#include "../Engine/Gameplay/Characters/CharacterRepository.h"
#include "../Engine/Gameplay/Context/GameContext.h"
#include "../Engine/Gameplay/Time/TimeSystem.h"
#include "../Engine/Gameplay/World/WorldService.h"
#include "../Engine/Platform/SDL/SdlApplication.h"

class GameApplication
{
public:
    GameApplication();

    bool initialize();
    void run();
    void shutdown();

private:
    void processEvents();
    void update(double deltaTime);
    void render();

    SdlApplication m_platform;
    GameLoop m_gameLoop;

    // Declaration order matters: services and context refer to these objects.
    GameState m_gameState;
    WorldService m_worldService;
    TimeSystem m_timeSystem;
    CharacterRepository m_characters;
    GameContext m_gameContext;
};
