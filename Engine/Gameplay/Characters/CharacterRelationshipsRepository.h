#pragma once

#include "../../Core/GameState/CharacterRelationshipsState.h"

#include <cstddef>
#include <string_view>

// Runtime access layer over persistent NPC-to-player relationship data.
// The repository does not own the state; GameState owns its lifetime.
class CharacterRelationshipsRepository final
{
public:
    explicit CharacterRelationshipsRepository(CharacterRelationshipsState& state) noexcept;

    CharacterRelationshipData* find(std::string_view characterId);
    const CharacterRelationshipData* find(std::string_view characterId) const;

    // Creates one relationship record for an NPC. Existing records are preserved.
    bool add(std::string_view characterId);
    bool remove(std::string_view characterId);

    std::size_t size() const noexcept;

private:
    CharacterRelationshipsState& m_state;
};
