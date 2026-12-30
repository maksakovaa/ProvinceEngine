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

bool CharacterRelationshipsRepository::remove(std::string_view characterId)
{
    return m_state.byCharacterId.erase(std::string(characterId)) > 0;
}

std::size_t CharacterRelationshipsRepository::size() const noexcept
{
    return m_state.byCharacterId.size();
}
