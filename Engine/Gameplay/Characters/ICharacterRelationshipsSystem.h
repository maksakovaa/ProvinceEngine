#pragma once

#include "RelationshipOperationResult.h"
#include "RelationshipValueResult.h"

#include <string_view>

class ICharacterRelationshipsSystem
{
public:
    virtual ~ICharacterRelationshipsSystem() = default;

    virtual RelationshipValueResult getValue(
        std::string_view characterId,
        std::string_view valueId) const = 0;

    // Returns false if the character, relationship record, or metric is absent.
    virtual bool hasValue(
        std::string_view characterId,
        std::string_view valueId) const = 0;

    // Creates the metric if it does not exist; otherwise replaces its value.
    virtual RelationshipOperationResult setValue(
        std::string_view characterId,
        std::string_view valueId,
        int value) = 0;

    // Changes an existing metric only. Missing metrics are not created.
    virtual RelationshipOperationResult changeValue(
        std::string_view characterId,
        std::string_view valueId,
        int amount) = 0;

    // Removes the metric without removing the NPC relationship record.
    virtual RelationshipOperationResult removeValue(
        std::string_view characterId,
        std::string_view valueId) = 0;
};
