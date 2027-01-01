#pragma once

#include "ICharacterEffectsSystem.h"
#include "ICharacters.h"

class CharacterEffectsSystem final : public ICharacterEffectsSystem
{
public:
    explicit CharacterEffectsSystem(ICharacters& characters) noexcept;

    CharacterEffectOperationResult addEffect(
        std::string_view characterId,
        CharacterEffect effect) override;

    CharacterEffectOperationResult removeEffect(
        std::string_view characterId,
        std::string_view effectId) override;

    CharacterEffectOperationResult advanceMinutes(
        std::string_view characterId,
        int minutes) override;

    CharacterEffectOperationResult advanceMinutes(
        CharacterData& character,
        int minutes) override;

private:
    ICharacters& m_characters;
};
