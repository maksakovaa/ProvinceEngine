#include "CharacterRelationshipsRepository.h"

#include <string>

CharacterRelationshipsRepository::CharacterRelationshipsRepository(
    CharacterRelationshipsState& state) noexcept
    : m_state(state)
{
}

CharacterRelationshipData* CharacterRelationshipsRepository::find(
    std::string_view characterId)
{
    const auto it = m_state.byCharacterId.find(std::string(characterId));
    return it != m_state.byCharacterId.end() ? &it->second : nullptr;
}

const CharacterRelationshipData* CharacterRelationshipsRepository::find(
    std::string_view characterId) const
{
    const auto it = m_state.byCharacterId.find(std::string(characterId));
    return it != m_state.byCharacterId.end() ? &it->second : nullptr;
}

bool CharacterRelationshipsRepository::add(std::string_view characterId)
{
    if (characterId.empty())
        return false;

    return m_state.byCharacterId.emplace(
        std::string(characterId),
        CharacterRelationshipData{}).second;
}

bool CharacterRelationshipsRepository::remove(const std::string& characterId)
{
    const auto it = m_state.byCharacterId.find(characterId);
    if (it == m_state.byCharacterId.end())
        return false;

    m_state.byCharacterId.erase(it);
    return true;
}

std::size_t CharacterRelationshipsRepository::size() const noexcept
{
    return m_state.byCharacterId.size();
}
