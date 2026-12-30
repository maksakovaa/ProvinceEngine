#include "CharacterRepository.h"

#include <string>
#include <utility>

CharacterRepository::CharacterRepository(CharactersState& state) noexcept
    : m_state(state)
{
}

CharacterData* CharacterRepository::find(std::string_view id)
{
    const auto it = m_state.byId.find(std::string(id));
    return it != m_state.byId.end() ? &it->second : nullptr;
}

const CharacterData* CharacterRepository::find(std::string_view id) const
{
    const auto it = m_state.byId.find(std::string(id));
    return it != m_state.byId.end() ? &it->second : nullptr;
}

bool CharacterRepository::add(CharacterData character)
{
    if (character.identity.id.empty())
        return false;

    const std::string id = character.identity.id;
    return m_state.byId.emplace(id, std::move(character)).second;
}

bool CharacterRepository::remove(const std::string& id)
{
    const auto it = m_state.byId.find(id);
    if (it == m_state.byId.end())
        return false;

    m_state.byId.erase(it);
    return true;
}

std::size_t CharacterRepository::size() const noexcept
{
    return m_state.byId.size();
}
