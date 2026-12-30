#include "Engine/Gameplay/Characters/CharacterRelationshipsSystem.h"
#include "Engine/Gameplay/Characters/CharacterRepository.h"

#include <cstdlib>
#include <limits>
#include <string>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

CharacterData makeCharacter(const std::string& id)
{
    CharacterData character;
    character.identity.id = id;
    character.identity.displayName = id;
    return character;
}

struct Fixture
{
    CharactersState charactersState;
    CharacterRelationshipsState relationshipsState;
    CharacterRepository characters{charactersState};
    CharacterRelationshipsRepository relationships{relationshipsState};
    CharacterRelationshipsSystem system{characters, relationships};

    Fixture()
    {
        require(characters.add(makeCharacter("npc_1")));
        require(relationships.add("npc_1"));
    }
};

void testSetCreatesAndOverwritesMetric()
{
    Fixture f;

    require(f.system.setValue("npc_1", "trust", 25)
        == RelationshipOperationResult::Success);
    require(f.system.hasValue("npc_1", "trust"));

    auto result = f.system.getValue("npc_1", "trust");
    require(result.result == RelationshipOperationResult::Success);
    require(result.value == 25);

    require(f.system.setValue("npc_1", "trust", 60)
        == RelationshipOperationResult::Success);
    result = f.system.getValue("npc_1", "trust");
    require(result.result == RelationshipOperationResult::Success);
    require(result.value == 60);
}

void testChangeOnlyUpdatesExistingMetric()
{
    Fixture f;

    require(f.system.changeValue("npc_1", "trust", 5)
        == RelationshipOperationResult::ValueNotFound);
    require(!f.system.hasValue("npc_1", "trust"));

    require(f.system.setValue("npc_1", "trust", 10)
        == RelationshipOperationResult::Success);
    require(f.system.changeValue("npc_1", "trust", -3)
        == RelationshipOperationResult::Success);

    const auto result = f.system.getValue("npc_1", "trust");
    require(result.result == RelationshipOperationResult::Success);
    require(result.value == 7);
}

void testRemoveDeletesOnlyMetric()
{
    Fixture f;

    require(f.system.setValue("npc_1", "trust", 30)
        == RelationshipOperationResult::Success);
    require(f.system.removeValue("npc_1", "trust")
        == RelationshipOperationResult::Success);

    require(!f.system.hasValue("npc_1", "trust"));
    require(f.relationships.find("npc_1") != nullptr);
    require(f.relationships.find("npc_1")->values.empty());
    require(f.system.removeValue("npc_1", "trust")
        == RelationshipOperationResult::ValueNotFound);
}

void testMissingCharacterAndRelationshipAreDistinct()
{
    Fixture f;

    require(f.system.getValue("missing", "trust").result
        == RelationshipOperationResult::CharacterNotFound);
    require(f.system.setValue("missing", "trust", 1)
        == RelationshipOperationResult::CharacterNotFound);

    require(f.relationships.remove(std::string("npc_1")));
    require(f.system.getValue("npc_1", "trust").result
        == RelationshipOperationResult::RelationshipNotFound);
    require(f.system.setValue("npc_1", "trust", 1)
        == RelationshipOperationResult::RelationshipNotFound);
}

void testMissingMetricIsReported()
{
    Fixture f;

    const auto result = f.system.getValue("npc_1", "unknown_metric");
    require(result.result == RelationshipOperationResult::ValueNotFound);
    require(result.value == 0);
    require(!f.system.hasValue("npc_1", "unknown_metric"));
    require(f.system.removeValue("npc_1", "unknown_metric")
        == RelationshipOperationResult::ValueNotFound);
}

void testEmptyIdsAreInvalid()
{
    Fixture f;

    require(f.system.getValue("", "trust").result
        == RelationshipOperationResult::InvalidArgument);
    require(f.system.getValue("npc_1", "").result
        == RelationshipOperationResult::InvalidArgument);
    require(f.system.setValue("", "trust", 1)
        == RelationshipOperationResult::InvalidArgument);
    require(f.system.changeValue("npc_1", "", 1)
        == RelationshipOperationResult::InvalidArgument);
    require(f.system.removeValue("npc_1", "")
        == RelationshipOperationResult::InvalidArgument);
    require(!f.system.hasValue("npc_1", ""));
}

void testPositiveOverflowDoesNotChangeValue()
{
    Fixture f;

    require(f.system.setValue("npc_1", "score", std::numeric_limits<int>::max())
        == RelationshipOperationResult::Success);
    require(f.system.changeValue("npc_1", "score", 1)
        == RelationshipOperationResult::ValueOverflow);

    const auto result = f.system.getValue("npc_1", "score");
    require(result.result == RelationshipOperationResult::Success);
    require(result.value == std::numeric_limits<int>::max());
}

void testNegativeOverflowDoesNotChangeValue()
{
    Fixture f;

    require(f.system.setValue("npc_1", "score", std::numeric_limits<int>::min())
        == RelationshipOperationResult::Success);
    require(f.system.changeValue("npc_1", "score", -1)
        == RelationshipOperationResult::ValueOverflow);

    const auto result = f.system.getValue("npc_1", "score");
    require(result.result == RelationshipOperationResult::Success);
    require(result.value == std::numeric_limits<int>::min());
}

void testZeroChangeIsSuccessfulForExistingMetric()
{
    Fixture f;

    require(f.system.setValue("npc_1", "score", 12)
        == RelationshipOperationResult::Success);
    require(f.system.changeValue("npc_1", "score", 0)
        == RelationshipOperationResult::Success);
    require(f.system.getValue("npc_1", "score").value == 12);
}
}

int main()
{
    testSetCreatesAndOverwritesMetric();
    testChangeOnlyUpdatesExistingMetric();
    testRemoveDeletesOnlyMetric();
    testMissingCharacterAndRelationshipAreDistinct();
    testMissingMetricIsReported();
    testEmptyIdsAreInvalid();
    testPositiveOverflowDoesNotChangeValue();
    testNegativeOverflowDoesNotChangeValue();
    testZeroChangeIsSuccessfulForExistingMetric();
}
