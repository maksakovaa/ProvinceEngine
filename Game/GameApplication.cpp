#include "GameApplication.h"

#include "../Engine/Persistence/WorldSaveSerializer.h"
#include "../Engine/Persistence/TimeSaveSerializer.h"
#include "../Engine/Persistence/CharactersSaveSerializer.h"
#include "../Engine/Persistence/CharacterRelationshipsSaveSerializer.h"

#include <SDL3/SDL.h>

#include <iostream>
#include <memory>
#include <utility>

GameApplication::GameApplication()
    : m_worldService(m_gameState.world)
    , m_timeSystem(m_gameState.time)
    , m_needsTimeProcessor(m_provinceNeedsRules)
    , m_gameTime(m_timeSystem, m_needsTimeProcessor)
    , m_characterRestSystem(m_gameTime)
    , m_characters(m_gameState.characters)
    , m_characterRelationships(m_gameState.characterRelationships)
    , m_characterCoordinator(m_characters, m_characters, m_characterRelationships)
    , m_characterNeedsSystem(m_characters)
    , m_characterRelationshipsSystem(m_characters, m_characterRelationships)
    , m_gameContext(
        m_worldService,
        m_gameTime,
        m_characters,
        m_characterCoordinator,
        m_characterNeedsSystem,
        m_characterRelationshipsSystem,
        m_characterRestSystem)
    , m_saveSystem(m_saveManager, m_saveCodec, m_saveStorage)
{
}

bool GameApplication::configurePersistence()
{
    if (m_persistenceReady)
        return true;

    const auto registerResult = [this](
        std::unique_ptr<ISaveSectionSerializer> serializer)
    {
        const auto result = m_saveManager.registerSerializer(std::move(serializer));
        if (!result.succeeded())
        {
            for (const auto& error : result.errors())
                std::cerr << "Save serializer registration failed: "
                          << error.message << '\n';
            return false;
        }
        return true;
    };

    if (!registerResult(std::make_unique<WorldSaveSerializer>())
        || !registerResult(std::make_unique<TimeSaveSerializer>())
        || !registerResult(std::make_unique<CharactersSaveSerializer>())
        || !registerResult(
            std::make_unique<CharacterRelationshipsSaveSerializer>()))
        return false;

    const auto finalizeResult = m_saveManager.finalizeRegistration();
    if (!finalizeResult.succeeded())
    {
        for (const auto& error : finalizeResult.errors())
            std::cerr << "Save registry finalization failed: "
                      << error.message << '\n';
        return false;
    }

    m_persistenceReady = true;
    return true;
}

bool GameApplication::initialize()
{
    if (!configurePersistence())
        return false;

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

SaveOperationResult GameApplication::saveGame(
    const std::filesystem::path& path)
{
    if (!m_persistenceReady)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        });
    }

    return m_saveSystem.save(path, m_gameState);
}

SaveOperationResult GameApplication::loadGame(
    const std::filesystem::path& path)
{
    if (!m_persistenceReady)
    {
        return SaveOperationResult({
            SaveError{
                SaveErrorCode::InvalidArgument, {}, {},
                "Persistence has not been initialized"
            }
        });
    }

    return m_saveSystem.load(path, m_gameState);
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
    (void)deltaTime;
}

void GameApplication::render()
{
}

void GameApplication::shutdown()
{
    m_gameLoop.stop();
    m_platform.shutdown();
}
