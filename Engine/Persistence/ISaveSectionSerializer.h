#pragma once

#include "SaveError.h"
#include "SaveValue.h"
#include "../Core/GameState/GameState.h"

#include <cstdint>
#include <string_view>

// Serializes exactly one named section of GameState.
//
// Implementations must:
// - read only the section they own during serialize();
// - write only the section they own during deserialize();
// - not perform file I/O;
// - not retain references or pointers to GameState or SaveValue arguments;
// - return true and clear error on success;
// - return false and populate error on failure.
//
// deserialize() is called with a temporary GameState while loading. The
// SaveManager commits that state only after every section and global
// integrity check has succeeded.
class ISaveSectionSerializer
{
public:
    virtual ~ISaveSectionSerializer() = default;

    // Stable, non-empty identifier stored in the save document.
    virtual std::string_view sectionId() const noexcept = 0;

    // Current schema version for this section. Starts at 1.
    virtual std::uint32_t schemaVersion() const noexcept = 0;

    // Whether this section must be present in a compatible save document.
    virtual bool required() const noexcept = 0;

    // On success, writes this section's payload to value.
    // On failure, value must remain unchanged.
    virtual bool serialize(
        const GameState& state,
        SaveValue& value,
        SaveError& error) const = 0;

    // Reads this section's payload into the matching section of state.
    // The caller supplies a temporary state, not the live game state.
    virtual bool deserialize(
        const SaveValue& value,
        GameState& state,
        SaveError& error) const = 0;

    // Serializers may explicitly support older payload versions and migrate
    // them into the current in-memory representation.
    virtual bool supportsSchemaVersion(std::uint32_t version) const noexcept
    {
        return version == schemaVersion();
    }

    virtual bool deserializeVersioned(
        const SaveValue& value,
        std::uint32_t version,
        GameState& state,
        SaveError& error) const
    {
        if (!supportsSchemaVersion(version))
            return false;
        return deserialize(value, state, error);
    }
};
