#include "ScenarioRegistry.h"

#include <algorithm>
#include <set>
#include <utility>

namespace
{
bool isValidScenarioDefinition(const ScenarioDefinition& definition)
{
    if (definition.scenarioId.empty() || definition.version == 0
        || definition.fragmentIds.empty())
        return false;

    std::set<std::string> uniqueFragments;
    for (const auto& fragmentId : definition.fragmentIds)
    {
        if (fragmentId.empty() || !uniqueFragments.insert(fragmentId).second)
            return false;
    }
    return true;
}
}

ScenarioRegistrationStatus ScenarioRegistry::registerScenario(
    ScenarioDefinition definition)
{
    std::vector<ScenarioDefinition> batch;
    batch.push_back(std::move(definition));
    return registerScenarios(std::move(batch));
}

ScenarioRegistrationStatus ScenarioRegistry::registerScenarios(
    std::vector<ScenarioDefinition> definitions)
{
    std::set<Key> incomingKeys;
    for (const auto& definition : definitions)
    {
        if (!isValidScenarioDefinition(definition))
            return ScenarioRegistrationStatus::InvalidDefinition;

        const Key key{definition.scenarioId, definition.version};
        if (m_definitions.find(key) != m_definitions.end()
            || !incomingKeys.insert(key).second)
            return ScenarioRegistrationStatus::AlreadyRegistered;
    }

    // Allocate all nodes before mutating the live registry.
    std::map<Key, ScenarioDefinition> staged;
    for (auto& definition : definitions)
    {
        const Key key{definition.scenarioId, definition.version};
        staged.emplace(key, std::move(definition));
    }

    // Merge preserves pointers/references to existing definitions.
    m_definitions.merge(staged);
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


bool ScenarioRegistry::hasCompleteFactoryCoverage() const
{
    for (const auto& entry : m_definitions)
    {
        const auto& definition = entry.second;
        for (const auto& fragmentId : definition.fragmentIds)
        {
            if (m_factories.find(FactoryKey{
                    definition.scenarioId, definition.version, fragmentId})
                == m_factories.end())
                return false;
        }
    }
    return true;
}
