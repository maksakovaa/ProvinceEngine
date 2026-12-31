#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Immutable metadata describing the fragments available in one scenario
// version. Executable coroutine factories are registered in a later layer.
struct ScenarioDefinition
{
    std::string scenarioId;
    std::uint32_t version = 1;
    std::vector<std::string> fragmentIds;
};

enum class ScenarioRegistrationStatus
{
    Registered,
    InvalidDefinition,
    AlreadyRegistered
};

class ScenarioRegistry final
{
public:
    ScenarioRegistrationStatus registerScenario(ScenarioDefinition definition);

    const ScenarioDefinition* find(
        std::string_view scenarioId,
        std::uint32_t version) const noexcept;

    bool containsFragment(
        std::string_view scenarioId,
        std::uint32_t version,
        std::string_view fragmentId) const noexcept;

    std::size_t size() const noexcept { return m_definitions.size(); }
    bool empty() const noexcept { return m_definitions.empty(); }

private:
    using Key = std::pair<std::string, std::uint32_t>;
    std::map<Key, ScenarioDefinition> m_definitions;
};
