#include "Engine/Gameplay/Scenarios/ScenarioRegistry.h"

#include <cstdlib>
#include <string>
#include <vector>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

void testRegisterAndFindExactVersion()
{
    ScenarioRegistry registry;
    require(registry.registerScenario(
        {"intro", 1, {"start", "meet_player"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.size() == 1);

    const auto* definition = registry.find("intro", 1);
    require(definition != nullptr);
    require(definition->scenarioId == "intro");
    require(definition->version == 1);
    require(definition->fragmentIds.size() == 2);
    require(registry.find("intro", 2) == nullptr);
    require(registry.find("missing", 1) == nullptr);
}

void testVersionsAreRegisteredIndependently()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"chapter", 1, {"start"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerScenario({"chapter", 2, {"start", "branch"}})
        == ScenarioRegistrationStatus::Registered);

    require(registry.size() == 2);
    require(registry.containsFragment("chapter", 1, "start"));
    require(!registry.containsFragment("chapter", 1, "branch"));
    require(registry.containsFragment("chapter", 2, "branch"));
}

void testRejectInvalidDefinitionsWithoutMutation()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"", 1, {"start"}})
        == ScenarioRegistrationStatus::InvalidDefinition);
    require(registry.registerScenario({"story", 0, {"start"}})
        == ScenarioRegistrationStatus::InvalidDefinition);
    require(registry.registerScenario({"story", 1, {}})
        == ScenarioRegistrationStatus::InvalidDefinition);
    require(registry.registerScenario({"story", 1, {"start", ""}})
        == ScenarioRegistrationStatus::InvalidDefinition);
    require(registry.registerScenario({"story", 1, {"start", "start"}})
        == ScenarioRegistrationStatus::InvalidDefinition);
    require(registry.empty());
}

void testDuplicateScenarioVersionIsRejected()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"start"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerScenario({"story", 1, {"other"}})
        == ScenarioRegistrationStatus::AlreadyRegistered);
    require(registry.size() == 1);
    require(registry.containsFragment("story", 1, "start"));
    require(!registry.containsFragment("story", 1, "other"));
}

void testFragmentLookupRejectsInvalidIds()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"start"}})
        == ScenarioRegistrationStatus::Registered);
    require(!registry.containsFragment("story", 1, ""));
    require(!registry.containsFragment("", 1, "start"));
    require(!registry.containsFragment("story", 0, "start"));
    require(!registry.containsFragment("story", 1, "missing"));
}
}

int main()
{
    testRegisterAndFindExactVersion();
    testVersionsAreRegisteredIndependently();
    testRejectInvalidDefinitionsWithoutMutation();
    testDuplicateScenarioVersionIsRejected();
    testFragmentLookupRejectsInvalidIds();
}
