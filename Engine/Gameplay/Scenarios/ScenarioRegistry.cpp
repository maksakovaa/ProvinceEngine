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

ScenarioFragmentRegistrationStatus ScenarioRegistry::registerFragmentFactory(
    std::string_view scenarioId,
    std::uint32_t version,
    std::string_view fragmentId,
    ScenarioFragmentFactory factory)
{
    if (!factory)
        return ScenarioFragmentRegistrationStatus::InvalidFactory;

    if (!find(scenarioId, version))
        return ScenarioFragmentRegistrationStatus::ScenarioNotFound;

    if (!containsFragment(scenarioId, version, fragmentId))
        return ScenarioFragmentRegistrationStatus::FragmentNotFound;

    const FactoryKey key{
        std::string(scenarioId), version, std::string(fragmentId)};
    if (m_factories.find(key) != m_factories.end())
        return ScenarioFragmentRegistrationStatus::AlreadyRegistered;

    m_factories.emplace(key, factory);
    return ScenarioFragmentRegistrationStatus::Registered;
}

const ScenarioDefinition* ScenarioRegistry::find(
    std::string_view scenarioId,
    std::uint32_t version) const
{
    if (scenarioId.empty() || version == 0)
        return nullptr;

    const auto it = m_definitions.find(Key{std::string(scenarioId), version});
    return it == m_definitions.end() ? nullptr : &it->second;
}

bool ScenarioRegistry::containsFragment(
    std::string_view scenarioId,
    std::uint32_t version,
    std::string_view fragmentId) const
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

bool ScenarioRegistry::hasFactory(
    std::string_view scenarioId,
    std::uint32_t version,
    std::string_view fragmentId) const
{
    if (scenarioId.empty() || version == 0 || fragmentId.empty())
        return false;

    return m_factories.find(FactoryKey{
        std::string(scenarioId), version, std::string(fragmentId)})
        != m_factories.end();
}

ScenarioTask ScenarioRegistry::createTask(
    std::string_view scenarioId,
    std::uint32_t version,
    std::string_view fragmentId,
    ScriptExecutionContext context) const
{
    if (!containsFragment(scenarioId, version, fragmentId))
        return {};

    const auto it = m_factories.find(FactoryKey{
        std::string(scenarioId), version, std::string(fragmentId)});
    if (it == m_factories.end())
        return {};

    return it->second(std::move(context));
}
