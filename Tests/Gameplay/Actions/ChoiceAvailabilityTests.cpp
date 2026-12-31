#include "Engine/Gameplay/Actions/ChoiceAvailabilityService.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

class TestEvaluator final : public IChoiceAvailabilityEvaluator
{
public:
    bool isAvailable(
        const ChoiceAvailabilityQuery& query) const noexcept override
    {
        return query.optionId != "locked"
            && !(query.scenarioId == "restricted"
                 && query.optionId == "special");
    }
};

ScenarioInstanceState makeWaitingInstance(
    std::string scenarioId = "dialogue")
{
    ScenarioInstanceState instance;
    instance.instanceId = "instance-1";
    instance.scenarioId = std::move(scenarioId);
    instance.waitState = PlayerChoiceWait{"main", "resume"};
    return instance;
}

void testFiltersStaticAndDynamicAvailability()
{
    ChoiceRegistry registry;
    require(registry.registerChoiceSet({
                "main",
                {{"open", "Open"}, {"locked", "Locked"},
                 {"disabled", "Disabled", false}}})
                == ChoiceRegistrationStatus::Registered,
            "register choices");

    TestEvaluator evaluator;
    ChoiceAvailabilityService service;
    const auto result = service.availableOptions(
        registry, makeWaitingInstance(), "main", evaluator);

    require(result.succeeded(), "availability evaluation succeeds");
    require(result.options.size() == 1, "static and dynamic filters applied");
    require(result.options.front().optionId == "open",
            "only available option remains");
}

void testEvaluatorReceivesScenarioContext()
{
    ChoiceRegistry registry;
    registry.registerChoiceSet({
        "main", {{"special", "Special"}, {"ordinary", "Ordinary"}}});

    TestEvaluator evaluator;
    ChoiceAvailabilityService service;
    const auto result = service.availableOptions(
        registry, makeWaitingInstance("restricted"), "main", evaluator);

    require(result.options.size() == 1, "scenario-specific evaluator condition");
    require(result.options.front().optionId == "ordinary",
            "scenario identifier is provided to evaluator");
}

void testRejectsWrongWaitAndUnknownChoiceSet()
{
    ChoiceRegistry registry;
    registry.registerChoiceSet({"main", {{"open", "Open"}}});
    TestEvaluator evaluator;
    ChoiceAvailabilityService service;

    auto instance = makeWaitingInstance();
    instance.waitState = NoScenarioWait{};
    require(service.availableOptions(registry, instance, "main", evaluator).status
                == ChoiceAvailabilityStatus::InstanceNotWaiting,
            "reject instance that is not waiting for a choice");

    instance = makeWaitingInstance();
    instance.waitState = PlayerChoiceWait{"other", "resume"};
    require(service.availableOptions(registry, instance, "main", evaluator).status
                == ChoiceAvailabilityStatus::InstanceNotWaiting,
            "reject mismatched choice set");

    instance = makeWaitingInstance();
    instance.waitState = PlayerChoiceWait{"missing", "resume"};
    require(service.availableOptions(registry, instance, "missing", evaluator).status
                == ChoiceAvailabilityStatus::ChoiceSetNotFound,
            "report missing choice definition after matching wait");
}

void testInvalidRequest()
{
    ChoiceRegistry registry;
    TestEvaluator evaluator;
    ChoiceAvailabilityService service;
    auto instance = makeWaitingInstance();
    instance.instanceId.clear();

    require(service.availableOptions(registry, instance, "main", evaluator).status
                == ChoiceAvailabilityStatus::InvalidRequest,
            "reject invalid instance");
}
}

int main()
{
    testFiltersStaticAndDynamicAvailability();
    testEvaluatorReceivesScenarioContext();
    testRejectsWrongWaitAndUnknownChoiceSet();
    testInvalidRequest();
    std::cout << "All ChoiceAvailability tests passed.\n";
    return 0;
}
