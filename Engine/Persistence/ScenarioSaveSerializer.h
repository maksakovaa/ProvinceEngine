#pragma once

#include "ISaveSectionSerializer.h"

// Persists script variables and active scenario call stacks.
// The section is optional so saves created before scenario support remain valid.
class ScenarioSaveSerializer final : public ISaveSectionSerializer
{
public:
    std::string_view sectionId() const noexcept override;
    std::uint32_t schemaVersion() const noexcept override;
    bool supportsSchemaVersion(std::uint32_t version) const noexcept override;
    bool required() const noexcept override;

    bool serialize(
        const GameState& state,
        SaveValue& value,
        SaveError& error) const override;

    bool deserialize(
        const SaveValue& value,
        GameState& state,
        SaveError& error) const override;

    bool deserializeVersioned(
        const SaveValue& value,
        std::uint32_t version,
        GameState& state,
        SaveError& error) const override;
};
