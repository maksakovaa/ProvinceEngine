#include "ScenarioRegistry.h"

#include <algorithm>
#include <set>
#include <utility>

ScenarioRegistrationStatus ScenarioRegistry::registerScenario(
    ScenarioDefinition definition)
{
    if (definition.scenarioId.empty() || definition.version == 0
        || definition.fragmentIds.empty())
        return ScenarioRegistrationStatus::InvalidDefinition;

    std::set<std::string> uniqueFragments;
    for (const auto& fragmentId : definition.fragmentIds)
    {
        if (fragmentId.empty() || !uniqueFragments.insert(fragmentId).second)
            return ScenarioRegistrationStatus::InvalidDefinition;
    }

    const Key key{definition.scenarioId, definition.version};
    if (m_definitions.find(key) != m_definitions.end())
        return ScenarioRegistrationStatus::AlreadyRegistered;

    m_definitions.emplace(key, std::move(definition));
    return ScenarioRegistrationStatus::Registered;
}

const ScenarioDefinition* ScenarioRegistry::find(
    std::string_view scenarioId,
    std::uint32_t version) const noexcept
{
    if (scenarioId.empty() || version == 0)
        return nullptr;

    const auto it = m_definitions.find(Key{std::string(scenarioId), version});
    return it == m_definitions.end() ? nullptr : &it->second;
}

bool ScenarioRegistry::containsFragment(
    std::string_view scenarioId,
    std::uint32_t version,
    std::string_view fragmentId) const noexcept
{
    if (fragmentId.empty())
        return false;

    const ScenarioDefinition* definition = find(scenarioId, version);
    if (!definition)
        return false;

    return std::find(
        definition->fragmentIds.begin(),
        definition->fragmentIds.end(),
        fragmentId) != definition->fragmentIds.end();
}
