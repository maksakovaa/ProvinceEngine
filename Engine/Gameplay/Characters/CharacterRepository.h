#pragma once

#include "ICharacters.h"
#include "ICharacterRegistry.h"
#include "../../Core/GameState/CharactersState.h"

// Runtime access layer over persistent character data.
// The repository does not own the state; GameState owns its lifetime.
class CharacterRepository final : public ICharacters, public ICharacterRegistry
{
public:
    explicit CharacterRepository(CharactersState& state) noexcept;

    CharacterData* find(std::string_view id) override;
    const CharacterData* find(std::string_view id) const override;

    bool add(CharacterData character) override;
    bool remove(std::string_view id) override;

    std::size_t size() const noexcept override;

private:
    CharactersState& m_state;
};
