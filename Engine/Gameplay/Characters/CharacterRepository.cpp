#include "CharacterRepository.h"

#include <utility>

CharacterData* CharacterRepository::find(std::string_view id) noexcept
{
    const auto it = m_characters.find(std::string(id));
    return it != m_characters.end() ? &it->second : nullptr;
}

const CharacterData* CharacterRepository::find(std::string_view id) const noexcept
{
    const auto it = m_characters.find(std::string(id));
    return it != m_characters.end() ? &it->second : nullptr;
}

bool CharacterRepository::add(CharacterData character)
{
    if (character.id.empty())
        return false;

    const std::string id = character.id;
    return m_characters.emplace(id, std::move(character)).second;
}

bool CharacterRepository::remove(std::string_view id)
{
    return m_characters.erase(std::string(id)) > 0;
}

std::size_t CharacterRepository::size() const noexcept
{
    return m_characters.size();
}
