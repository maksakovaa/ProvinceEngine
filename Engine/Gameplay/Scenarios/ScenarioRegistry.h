#pragma once

#include "ScenarioTask.h"
#include "ScriptExecutionContext.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

// The coroutine receives its context by value. The context is a reference
// view, so the execution owner must keep its referenced stores and frame alive.
using ScenarioFragmentFactory = ScenarioTask (*)(ScriptExecutionContext);

struct ScenarioTransition
{
    std::string fromFragmentId;
    std::string toFragmentId;
    // True when this edge can only be taken after an external wait signal.
    bool requiresSignal = false;
};

struct ScenarioGraphMetadata
{
    std::vector<std::string> entryFragmentIds;
    std::vector<ScenarioTransition> transitions;
    std::vector<std::string> terminalFragmentIds;
};

struct ScenarioDefinition
{
    std::string scenarioId;
    std::uint32_t version = 1;
    std::vector<std::string> fragmentIds;
    std::optional<ScenarioGraphMetadata> graph = std::nullopt;
};

enum class ScenarioRegistrationStatus
{
    Registered,
    InvalidDefinition,
    AlreadyRegistered
};

enum class ScenarioFragmentRegistrationStatus
{
    Registered,
    InvalidFactory,
    ScenarioNotFound,
    FragmentNotFound,
    AlreadyRegistered
};

class ScenarioRegistry final
{
public:
    ScenarioRegistrationStatus registerScenario(ScenarioDefinition definition);
    // Registers a complete batch or leaves definitions unchanged.
    ScenarioRegistrationStatus registerScenarios(
        std::vector<ScenarioDefinition> definitions);

    ScenarioFragmentRegistrationStatus registerFragmentFactory(
        std::string_view scenarioId,
        std::uint32_t version,
        std::string_view fragmentId,
        ScenarioFragmentFactory factory);

    const ScenarioDefinition* find(
        std::string_view scenarioId,
        std::uint32_t version) const;

    bool containsFragment(
        std::string_view scenarioId,
        std::uint32_t version,
        std::string_view fragmentId) const;

    bool hasFactory(
        std::string_view scenarioId,
        std::uint32_t version,
        std::string_view fragmentId) const;

    // The returned task belongs to the caller, not to the registry.
    // Returns an invalid task when no factory is registered for this fragment.
    ScenarioTask createTask(
        std::string_view scenarioId,
        std::uint32_t version,
        std::string_view fragmentId,
        ScriptExecutionContext context) const;

    // True only when every fragment declared by every definition has a C++ factory.
    bool hasCompleteFactoryCoverage() const;

    const std::map<std::pair<std::string, std::uint32_t>, ScenarioDefinition>&
    definitions() const noexcept
    {
        return m_definitions;
    }

    std::size_t size() const noexcept { return m_definitions.size(); }
    std::size_t factoryCount() const noexcept { return m_factories.size(); }
    bool empty() const noexcept { return m_definitions.empty(); }

private:
    using Key = std::pair<std::string, std::uint32_t>;
    using FactoryKey = std::tuple<std::string, std::uint32_t, std::string>;

    std::map<Key, ScenarioDefinition> m_definitions;
    std::map<FactoryKey, ScenarioFragmentFactory> m_factories;
};
