#pragma once

#include "../Characters/ICharacters.h"
#include "../Characters/ICharacterManagement.h"
#include "../Characters/ICharacterNeedsSystem.h"
#include "../Characters/ICharacterRelationshipsSystem.h"
#include "../Characters/ICharacterRestSystem.h"
#include "../Time/IGameTime.h"
#include "../World/IWorld.h"
#include "../../Resources/Media/IMediaLoader.h"

class GameContext final
{
public:
    GameContext(
        IWorld& world,
        IGameTime& time,
        ICharacters& characters,
        ICharacterManagement& characterManagement,
        ICharacterNeedsSystem& characterNeeds,
        ICharacterRelationshipsSystem& characterRelationships,
        ICharacterRestSystem& characterRest) noexcept
        : m_world(world)
        , m_time(time)
        , m_characters(characters)
        , m_characterManagement(characterManagement)
        , m_characterNeeds(characterNeeds)
        , m_characterRelationships(characterRelationships)
        , m_characterRest(characterRest)
    {
    }

    IWorld& world() const noexcept { return m_world; }
    IGameTime& time() const noexcept { return m_time; }
    ICharacters& characters() const noexcept { return m_characters; }
    ICharacterManagement& characterManagement() const noexcept { return m_characterManagement; }
    ICharacterNeedsSystem& characterNeeds() const noexcept { return m_characterNeeds; }
    ICharacterRelationshipsSystem& characterRelationships() const noexcept { return m_characterRelationships; }
    ICharacterRestSystem& characterRest() const noexcept { return m_characterRest; }

    void setMediaLoader(IMediaLoader* loader) noexcept { m_mediaLoader = loader; }
    IMediaLoader* media() const noexcept { return m_mediaLoader; }

private:
    IWorld& m_world;
    IGameTime& m_time;
    ICharacters& m_characters;
    ICharacterManagement& m_characterManagement;
    ICharacterNeedsSystem& m_characterNeeds;
    ICharacterRelationshipsSystem& m_characterRelationships;
    ICharacterRestSystem& m_characterRest;
    IMediaLoader* m_mediaLoader = nullptr;
};
