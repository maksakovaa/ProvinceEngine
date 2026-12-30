#include "GameApplication.h"

#include <SDL3/SDL.h>
#include <iostream>

GameApplication::GameApplication()
    : m_worldService(m_gameState.world)
    , m_timeSystem(m_gameState.time)
    , m_needsTimeProcessor(m_provinceNeedsRules)
    , m_gameTime(m_timeSystem, m_needsTimeProcessor)
    , m_characterRestSystem(m_gameTime)
    , m_characters(m_gameState.characters)
    , m_characterRelationships(m_gameState.characterRelationships)
    , m_characterNeedsSystem(m_characters)
    , m_gameContext(m_worldService, m_gameTime, m_characters, m_characterNeedsSystem, m_characterRestSystem)
{
}

bool GameApplication::initialize()
{
    // Начальные значения GameState заданы по умолчанию.
    if (!m_platform.initialize(
        "Province Engine",
        1280,
        720))
    {
        std::cerr << "SDL initialization failed: "
                  << SDL_GetError() << '\n';

        return false;
    }

    return true;
}

void GameApplication::run()
{
    m_gameLoop.run({
        [this]() { processEvents(); },
        [this](double deltaTime) { update(deltaTime); },
        [this]() { render(); }
    });
}

void GameApplication::processEvents()
{
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
            m_gameLoop.stop();
    }
}

void GameApplication::update(double deltaTime)
{
    // Здесь позднее будет вызываться обновление игровых систем.
    (void)deltaTime;
}

void GameApplication::render()
{
    // Здесь позднее будет выполняться отрисовка кадра.
}

void GameApplication::shutdown()
{
    m_gameLoop.stop();
    m_platform.shutdown();
}
