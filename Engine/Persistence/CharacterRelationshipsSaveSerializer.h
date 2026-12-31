#pragma once

#include "ISaveSectionSerializer.h"

// Persists NPC-to-player relationship metrics.
// Character records themselves are owned by CharactersSaveSerializer.
class CharacterRelationshipsSaveSerializer final : public ISaveSectionSerializer
{
public:
    std::string_view sectionId() const noexcept override;
    std::uint32_t schemaVersion() const noexcept override;
    bool required() const noexcept override;

    bool serialize(
        const GameState& state,
        SaveValue& value,
        SaveError& error) const override;

    bool deserialize(
        const SaveValue& value,
        GameState& state,
        SaveError& error) const override;
};
