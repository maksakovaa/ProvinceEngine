#pragma once

#include "../../Core/GameState/CharacterEffect.h"

#include <string_view>

struct CharacterData;

enum class CharacterEffectOperationResult
{
    Success,
    InvalidArgument,
    CharacterNotFound,
    EffectNotFound,
    EffectAlreadyActive,
    InvalidDuration
};

// Owns the lifecycle of active effects without presentation dependencies.
class ICharacterEffectsSystem
{
public:
    virtual ~ICharacterEffectsSystem() = default;

    virtual CharacterEffectOperationResult addEffect(
        std::string_view characterId,
        CharacterEffect effect) = 0;

    virtual CharacterEffectOperationResult removeEffect(
        std::string_view characterId,
        std::string_view effectId) = 0;

    // Advances effect durations by explicit in-game minutes.
    // Effects reaching zero are removed; permanent effects are unchanged.
    virtual CharacterEffectOperationResult advanceMinutes(
        std::string_view characterId,
        int minutes) = 0;

    // Advances effects on an already resolved character instance.
    virtual CharacterEffectOperationResult advanceMinutes(
        CharacterData& character,
        int minutes) = 0;
};
