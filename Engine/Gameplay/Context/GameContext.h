#pragma once

#include "../Characters/ICharacters.h"
#include "../Characters/ICharacterNeedsSystem.h"
#include "../Characters/ICharacterRestSystem.h"
#include "../Time/IGameTime.h"
#include "../World/IWorld.h"

// A narrow access point to gameplay capabilities.
// Time advances through IGameTime so elapsed-hour systems cannot be bypassed.
class GameContext final
{
public:
    GameContext(
        IWorld& world,
        IGameTime& time,
        ICharacters& characters,
        ICharacterNeedsSystem& characterNeeds,
        ICharacterRestSystem& characterRest) noexcept
        : m_world(world)
        , m_time(time)
        , m_characters(characters)
        , m_characterNeeds(characterNeeds)
        , m_characterRest(characterRest)
    {
    }

    IWorld& world() const noexcept { return m_world; }
    IGameTime& time() const noexcept { return m_time; }
    ICharacters& characters() const noexcept { return m_characters; }
    ICharacterNeedsSystem& characterNeeds() const noexcept { return m_characterNeeds; }
    ICharacterRestSystem& characterRest() const noexcept { return m_characterRest; }

private:
    IWorld& m_world;
    IGameTime& m_time;
    ICharacters& m_characters;
    ICharacterNeedsSystem& m_characterNeeds;
    ICharacterRestSystem& m_characterRest;
};
