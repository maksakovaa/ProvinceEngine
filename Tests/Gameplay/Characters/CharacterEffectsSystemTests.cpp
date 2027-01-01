#include "Engine/Gameplay/Characters/CharacterEffectsSystem.h"
#include "Engine/Gameplay/Characters/CharacterRepository.h"

#include <cstdlib>
#include <string>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

struct Fixture
{
    CharactersState state;
    CharacterRepository characters{state};
    CharacterEffectsSystem system{characters};

    Fixture()
    {
        CharacterData character;
        character.identity.id = "hero";
        character.identity.displayName = "Hero";
        require(characters.add(std::move(character)));
    }

    const CharacterData& hero() const
    {
        return *characters.find("hero");
    }
};

CharacterEffect timedEffect(std::string id, int minutes)
{
    CharacterEffect effect;
    effect.id = std::move(id);
    effect.remainingGameMinutes = minutes;
    return effect;
}

void testAddAndRejectDuplicate()
{
    Fixture f;
    require(f.system.addEffect("hero", timedEffect("blessed", 30))
        == CharacterEffectOperationResult::Success);
    require(f.hero().activeEffects.size() == 1);
    require(f.system.addEffect("hero", timedEffect("blessed", 20))
        == CharacterEffectOperationResult::EffectAlreadyActive);
    require(f.hero().activeEffects.size() == 1);
}

void testRejectInvalidEffects()
{
    Fixture f;
    require(f.system.addEffect("hero", timedEffect("", 10))
        == CharacterEffectOperationResult::InvalidArgument);
    require(f.system.addEffect("hero", timedEffect("expired", 0))
        == CharacterEffectOperationResult::InvalidDuration);

    CharacterEffect invalidStacks = timedEffect("stacked", 10);
    invalidStacks.stacks = 0;
    require(f.system.addEffect("hero", invalidStacks)
        == CharacterEffectOperationResult::InvalidDuration);
    require(f.hero().activeEffects.empty());
}

void testRemoveOnlyRequestedEffect()
{
    Fixture f;
    require(f.system.addEffect("hero", timedEffect("first", 10))
        == CharacterEffectOperationResult::Success);
    require(f.system.addEffect("hero", timedEffect("second", 20))
        == CharacterEffectOperationResult::Success);
    require(f.system.removeEffect("hero", "first")
        == CharacterEffectOperationResult::Success);
    require(f.hero().activeEffects.size() == 1);
    require(f.hero().activeEffects.front().id == "second");
    require(f.system.removeEffect("hero", "first")
        == CharacterEffectOperationResult::EffectNotFound);
}

void testAdvanceExpiresTimedEffectsAndKeepsPermanent()
{
    Fixture f;
    require(f.system.addEffect("hero", timedEffect("short", 5))
        == CharacterEffectOperationResult::Success);
    require(f.system.addEffect("hero", timedEffect("long", 12))
        == CharacterEffectOperationResult::Success);

    CharacterEffect permanent;
    permanent.id = "permanent";
    require(f.system.addEffect("hero", permanent)
        == CharacterEffectOperationResult::Success);

    require(f.system.advanceMinutes("hero", 5)
        == CharacterEffectOperationResult::Success);
    require(f.hero().activeEffects.size() == 2);
    require(f.hero().activeEffects[0].id == "long");
    require(f.hero().activeEffects[0].remainingGameMinutes == 7);
    require(f.hero().activeEffects[1].id == "permanent");
    require(!f.hero().activeEffects[1].remainingGameMinutes);

    require(f.system.advanceMinutes("hero", 7)
        == CharacterEffectOperationResult::Success);
    require(f.hero().activeEffects.size() == 1);
    require(f.hero().activeEffects.front().id == "permanent");
}

void testZeroMinutesIsNoOpAndNegativeIsRejected()
{
    Fixture f;
    require(f.system.addEffect("hero", timedEffect("timed", 10))
        == CharacterEffectOperationResult::Success);
    require(f.system.advanceMinutes("hero", 0)
        == CharacterEffectOperationResult::Success);
    require(f.hero().activeEffects.front().remainingGameMinutes == 10);
    require(f.system.advanceMinutes("hero", -1)
        == CharacterEffectOperationResult::InvalidDuration);
    require(f.hero().activeEffects.front().remainingGameMinutes == 10);
}

void testMissingCharacterAndInvalidIds()
{
    Fixture f;
    require(f.system.addEffect("", timedEffect("x", 1))
        == CharacterEffectOperationResult::InvalidArgument);
    require(f.system.addEffect("missing", timedEffect("x", 1))
        == CharacterEffectOperationResult::CharacterNotFound);
    require(f.system.removeEffect("hero", "")
        == CharacterEffectOperationResult::InvalidArgument);
    require(f.system.advanceMinutes("missing", 1)
        == CharacterEffectOperationResult::CharacterNotFound);
}
}

int main()
{
    testAddAndRejectDuplicate();
    testRejectInvalidEffects();
    testRemoveOnlyRequestedEffect();
    testAdvanceExpiresTimedEffectsAndKeepsPermanent();
    testZeroMinutesIsNoOpAndNegativeIsRejected();
    testMissingCharacterAndInvalidIds();
}
