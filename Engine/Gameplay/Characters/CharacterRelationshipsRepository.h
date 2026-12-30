#pragma once

#include "../../Core/GameState/CharacterRelationshipsState.h"

#include <cstddef>
#include <string>
#include <string_view>

class CharacterRelationshipsRepository final
{
public:
    explicit CharacterRelationshipsRepository(CharacterRelationshipsState& state) noexcept;

    CharacterRelationshipData* find(std::string_view characterId);
    const CharacterRelationshipData* find(std::string_view characterId) const;

    bool add(std::string_view characterId);
    bool remove(const std::string& characterId);

    std::size_t size() const noexcept;

private:
    CharacterRelationshipsState& m_state;
};
