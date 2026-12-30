#pragma once

#include "ICharacters.h"
#include "ICharacterRegistry.h"
#include "../../Core/GameState/CharactersState.h"

class CharacterRepository final : public ICharacters, public ICharacterRegistry
{
public:
    explicit CharacterRepository(CharactersState& state) noexcept;

    CharacterData* find(std::string_view id) override;
    const CharacterData* find(std::string_view id) const override;

    bool add(CharacterData character) override;
    bool remove(const std::string& id) override;

    std::size_t size() const noexcept override;

private:
    CharactersState& m_state;
};
