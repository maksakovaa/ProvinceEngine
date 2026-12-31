#include "Engine/Gameplay/Actions/ChoiceAvailabilityService.h"
#include "Engine/Gameplay/Actions/ChoiceConditionEvaluator.h"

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

class TestValues final : public IChoiceConditionValueProvider
{
public:
    std::optional<double> readNumber(
        const ChoiceAvailabilityQuery&,
        std::string_view valueId) const noexcept override
    {
        if (valueId == "credits")
            return 15.0;
        return std::nullopt;
    }

    std::optional<bool> readFlag(
        const ChoiceAvailabilityQuery&,
        std::string_view valueId) const noexcept override
    {
        if (valueId == "has_key")
            return true;
        if (valueId == "is_injured")
            return false;
        return std::nullopt;
    }
};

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

void testNumericAndFlagConditions()
{
    ChoiceRegistry registry;
    ChoiceCondition numeric;
    numeric.kind = ChoiceConditionKind::NumericComparison;
    numeric.valueId = "credits";
    numeric.comparison = ChoiceNumericComparison::GreaterOrEqual;
    numeric.number = 10.0;

    ChoiceCondition flag;
    flag.kind = ChoiceConditionKind::Flag;
    flag.valueId = "has_key";

    ChoiceCondition missing;
    missing.kind = ChoiceConditionKind::Flag;
    missing.valueId = "missing_flag";

    require(registry.registerChoiceSet({
                "main",
                {{"enough", "Enough", true, numeric},
                 {"key", "Key", true, flag},
                 {"missing", "Missing", true, missing}}})
                == ChoiceRegistrationStatus::Registered,
            "register leaf conditions");

    TestValues values;
    ChoiceConditionEvaluator evaluator(values);
    ChoiceAvailabilityService service;
    const auto result = service.availableOptions(
        registry, makeWaitingInstance(), "main", evaluator);

    require(result.options.size() == 2,
            "numeric and present flag conditions pass; missing flag fails");
    require(result.options[0].optionId == "enough"
                && result.options[1].optionId == "key",
            "leaf condition results preserve option order");
}

void testAllNumericComparisons()
{
    ChoiceRegistry registry;
    const auto makeCondition = [](ChoiceNumericComparison comparison)
    {
        ChoiceCondition condition;
        condition.kind = ChoiceConditionKind::NumericComparison;
        condition.valueId = "credits";
        condition.comparison = comparison;
        condition.number = 15.0;
        return condition;
    };

    require(registry.registerChoiceSet({
                "main",
                {{"eq", "Equal", true, makeCondition(ChoiceNumericComparison::Equal)},
                 {"ne", "Not equal", true, makeCondition(ChoiceNumericComparison::NotEqual)},
                 {"lt", "Less", true, makeCondition(ChoiceNumericComparison::Less)},
                 {"le", "Less or equal", true, makeCondition(ChoiceNumericComparison::LessOrEqual)},
                 {"gt", "Greater", true, makeCondition(ChoiceNumericComparison::Greater)},
                 {"ge", "Greater or equal", true, makeCondition(ChoiceNumericComparison::GreaterOrEqual)}}})
                == ChoiceRegistrationStatus::Registered,
            "register numeric comparison variants");

    TestValues values;
    ChoiceConditionEvaluator evaluator(values);
    ChoiceAvailabilityService service;
    const auto result = service.availableOptions(
        registry, makeWaitingInstance(), "main", evaluator);

    require(result.options.size() == 3,
            "all numeric operators produce expected outcomes");
    require(result.options[0].optionId == "eq"
                && result.options[1].optionId == "le"
                && result.options[2].optionId == "ge",
            "equal, less-or-equal and greater-or-equal comparisons");
}

void testCompositeConditions()
{
    ChoiceRegistry registry;

    ChoiceCondition credits;
    credits.kind = ChoiceConditionKind::NumericComparison;
    credits.valueId = "credits";
    credits.comparison = ChoiceNumericComparison::Greater;
    credits.number = 10.0;

    ChoiceCondition key;
    key.kind = ChoiceConditionKind::Flag;
    key.valueId = "has_key";

    ChoiceCondition injured;
    injured.kind = ChoiceConditionKind::Flag;
    injured.valueId = "is_injured";

    ChoiceCondition any;
    any.kind = ChoiceConditionKind::Any;
    any.children = {key, injured};

    ChoiceCondition all;
    all.kind = ChoiceConditionKind::All;
    all.children = {credits, any};

    ChoiceCondition notInjured;
    notInjured.kind = ChoiceConditionKind::Not;
    notInjured.children = {injured};

    require(registry.registerChoiceSet({
                "main",
                {{"all", "All", true, all},
                 {"not", "Not", true, notInjured}}})
                == ChoiceRegistrationStatus::Registered,
            "register composite conditions");

    TestValues values;
    ChoiceConditionEvaluator evaluator(values);
    ChoiceAvailabilityService service;
    const auto result = service.availableOptions(
        registry, makeWaitingInstance(), "main", evaluator);

    require(result.options.size() == 2,
            "AND, OR and NOT compose correctly");
}

void testDefaultEvaluatorHidesConditionalOptions()
{
    ChoiceRegistry registry;
    ChoiceCondition condition;
    condition.kind = ChoiceConditionKind::Flag;
    condition.valueId = "has_key";
    require(registry.registerChoiceSet({
                "main",
                {{"unconditional", "Always"},
                 {"conditional", "Requires key", true, condition}}})
                == ChoiceRegistrationStatus::Registered,
            "register conditional and unconditional options");

    AllowAllChoiceAvailabilityEvaluator safeDefault;
    ChoiceAvailabilityService service;
    const auto result = service.availableOptions(
        registry, makeWaitingInstance(), "main", safeDefault);

    require(result.options.size() == 1
                && result.options.front().optionId == "unconditional",
            "default evaluator fails closed for conditional option");
}

void testInvalidAndDeepConditionsFailClosed()
{
    ChoiceRegistry registry;
    ChoiceCondition invalid;
    invalid.kind = ChoiceConditionKind::Not;
    invalid.children.clear();

    require(registry.registerChoiceSet({
                "invalid", {{"option", "Option", true, invalid}}})
                == ChoiceRegistrationStatus::InvalidChoiceSet,
            "registry rejects malformed condition");

    ChoiceCondition deep;
    deep.kind = ChoiceConditionKind::Flag;
    deep.valueId = "has_key";
    for (std::size_t i = 0; i < ChoiceConditionLimits::MaxDepth; ++i)
    {
        ChoiceCondition parent;
        parent.kind = ChoiceConditionKind::Not;
        parent.children.push_back(std::move(deep));
        deep = std::move(parent);
    }
    require(!isValidChoiceCondition(deep),
            "condition depth limit is enforced");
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
    testNumericAndFlagConditions();
    testAllNumericComparisons();
    testCompositeConditions();
    testInvalidAndDeepConditionsFailClosed();
    testDefaultEvaluatorHidesConditionalOptions();
    testInvalidRequest();
    std::cout << "All ChoiceAvailability tests passed.\n";
    return 0;
}
