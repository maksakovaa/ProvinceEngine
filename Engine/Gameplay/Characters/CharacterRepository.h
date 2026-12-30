#pragma once

#include "ICharacters.h"

#include <string>
#include <unordered_map>

// In-memory implementation of ICharacters.
// Character data is owned by the repository; returned pointers remain valid
// until the corresponding character is removed.
class CharacterRepository final : public ICharacters
{
public:
    CharacterData* find(std::string_view id) noexcept override;
    const CharacterData* find(std::string_view id) const noexcept override;

    bool add(CharacterData character) override;
    bool remove(std::string_view id) override;

    std::size_t size() const noexcept override;

private:
    std::unordered_map<std::string, CharacterData> m_characters;
};
