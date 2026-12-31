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

ScenarioTask startFragment(ScriptExecutionContext context)
{
    (void)context;
    co_yield ContinueInstruction{"after_start"};
}

ScenarioTask alternateFragment(ScriptExecutionContext context)
{
    (void)context;
    co_yield CompleteInstruction{};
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

void testRegisterFactoryAndCreateOwnedTask()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"start", "alternate"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "start", startFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory(
        "story", 1, "alternate", alternateFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.factoryCount() == 2);
    require(registry.hasFactory("story", 1, "start"));

    VariableStore globals;
    VariableStore instanceVariables;
    ScriptFrame frame{"story", "start"};
    ScriptExecutionContext context{globals, instanceVariables, frame};
    auto task = registry.createTask("story", 1, "start", context);

    require(task.valid());
    require(task.resume() == ScenarioTaskResumeStatus::Suspended);
    const auto* instruction = task.currentInstruction();
    require(instruction != nullptr);
    require(std::holds_alternative<ContinueInstruction>(*instruction));
    require(std::get<ContinueInstruction>(*instruction).nextPointId
        == "after_start");
}

void testFactoryRegistrationRejectsUnknownAndDuplicateEntries()
{
    ScenarioRegistry registry;
    require(registry.registerFragmentFactory("story", 1, "start", startFragment)
        == ScenarioFragmentRegistrationStatus::ScenarioNotFound);
    require(registry.registerScenario({"story", 1, {"start"}})
        == ScenarioRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "missing", startFragment)
        == ScenarioFragmentRegistrationStatus::FragmentNotFound);
    require(registry.registerFragmentFactory("story", 1, "start", nullptr)
        == ScenarioFragmentRegistrationStatus::InvalidFactory);
    require(registry.registerFragmentFactory("story", 1, "start", startFragment)
        == ScenarioFragmentRegistrationStatus::Registered);
    require(registry.registerFragmentFactory("story", 1, "start", startFragment)
        == ScenarioFragmentRegistrationStatus::AlreadyRegistered);
}

void testCreateTaskWithoutFactoryReturnsInvalidTask()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"story", 1, {"start"}})
        == ScenarioRegistrationStatus::Registered);

    VariableStore globals;
    VariableStore instanceVariables;
    ScriptFrame frame{"story", "start"};
    ScriptExecutionContext context{globals, instanceVariables, frame};
    auto task = registry.createTask("story", 1, "start", context);

    require(!task.valid());
    require(!registry.hasFactory("story", 1, "start"));
}
}

int main()
{
    testRegisterAndFindExactVersion();
    testVersionsAreRegisteredIndependently();
    testRejectInvalidDefinitionsWithoutMutation();
    testDuplicateScenarioVersionIsRejected();
    testFragmentLookupRejectsInvalidIds();
    testRegisterFactoryAndCreateOwnedTask();
    testFactoryRegistrationRejectsUnknownAndDuplicateEntries();
    testCreateTaskWithoutFactoryReturnsInvalidTask();
}
