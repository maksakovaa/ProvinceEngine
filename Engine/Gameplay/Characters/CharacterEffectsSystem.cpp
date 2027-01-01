#include "CharacterEffectsSystem.h"

#include <algorithm>
#include <string>
#include <utility>

CharacterEffectsSystem::CharacterEffectsSystem(ICharacters& characters) noexcept
    : m_characters(characters)
{
}

CharacterEffectOperationResult CharacterEffectsSystem::addEffect(
    std::string_view characterId,
    CharacterEffect effect)
{
    if (characterId.empty() || effect.id.empty())
        return CharacterEffectOperationResult::InvalidArgument;

    if ((effect.remainingGameMinutes && *effect.remainingGameMinutes <= 0)
        || effect.stacks < 1)
    {
        return CharacterEffectOperationResult::InvalidDuration;
    }

    CharacterData* character = m_characters.find(characterId);
    if (!character)
        return CharacterEffectOperationResult::CharacterNotFound;

    const auto existing = std::find_if(
        character->activeEffects.begin(),
        character->activeEffects.end(),
        [&effect](const CharacterEffect& active) {
            return active.id == effect.id;
        });

    if (existing != character->activeEffects.end())
        return CharacterEffectOperationResult::EffectAlreadyActive;

    character->activeEffects.push_back(std::move(effect));
    return CharacterEffectOperationResult::Success;
}

CharacterEffectOperationResult CharacterEffectsSystem::removeEffect(
    std::string_view characterId,
    std::string_view effectId)
{
    if (characterId.empty() || effectId.empty())
        return CharacterEffectOperationResult::InvalidArgument;

    CharacterData* character = m_characters.find(characterId);
    if (!character)
        return CharacterEffectOperationResult::CharacterNotFound;

    const auto existing = std::find_if(
        character->activeEffects.begin(),
        character->activeEffects.end(),
        [effectId](const CharacterEffect& active) {
            return active.id == effectId;
        });

    if (existing == character->activeEffects.end())
        return CharacterEffectOperationResult::EffectNotFound;

    character->activeEffects.erase(existing);
    return CharacterEffectOperationResult::Success;
}

CharacterEffectOperationResult CharacterEffectsSystem::advanceMinutes(
    std::string_view characterId,
    int minutes)
{
    if (characterId.empty())
        return CharacterEffectOperationResult::InvalidArgument;

    if (minutes < 0)
        return CharacterEffectOperationResult::InvalidDuration;

    CharacterData* character = m_characters.find(characterId);
    if (!character)
        return CharacterEffectOperationResult::CharacterNotFound;

    return advanceMinutes(*character, minutes);
}

CharacterEffectOperationResult CharacterEffectsSystem::advanceMinutes(
    CharacterData& character,
    int minutes)
{
    if (minutes < 0)
        return CharacterEffectOperationResult::InvalidDuration;

    if (minutes == 0)
        return CharacterEffectOperationResult::Success;

    auto& effects = character.activeEffects;
    effects.erase(
        std::remove_if(
            effects.begin(),
            effects.end(),
            [minutes](CharacterEffect& effect) {
                if (!effect.remainingGameMinutes)
                    return false;

                if (minutes >= *effect.remainingGameMinutes)
                    return true;

                *effect.remainingGameMinutes -= minutes;
                return false;
            }),
        effects.end());

    return CharacterEffectOperationResult::Success;
}
