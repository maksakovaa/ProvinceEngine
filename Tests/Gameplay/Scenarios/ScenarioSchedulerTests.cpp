#include "Engine/Gameplay/Scenarios/ScenarioScheduler.h"

#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

ScenarioInstanceState makeInstance(std::string id)
{
    ScenarioInstanceState instance;
    instance.instanceId = std::move(id);
    instance.scenarioId = "test";
    instance.execution.push(ScriptFrame("test", "waiting"));
    instance.waitState = EventWait{"continue", "resumed"};
    return instance;
}

void testDispatchRespectsBudgetAndPreservesOrder()
{
    GameState state;
    state.scenarios.instances.push_back(makeInstance("one"));
    state.scenarios.instances.push_back(makeInstance("two"));
    state.scenarios.instances.push_back(makeInstance("three"));

    const std::vector<ScenarioResumeRequest> ready = {
        {"one", "resumed", ScenarioResumeReason::Event, "continue"},
        {"two", "resumed", ScenarioResumeReason::Event, "continue"},
        {"three", "resumed", ScenarioResumeReason::Event, "continue"}
    };

    const auto result = ScenarioScheduler{}.processReady(state, ready, 2);
    require(result.processed.size() == 2);
    require(result.processed[0].succeeded());
    require(result.processed[0].instanceId == "one");
    require(result.processed[1].succeeded());
    require(result.processed[1].instanceId == "two");
    require(result.deferred.size() == 1);
    require(result.deferred[0].instanceId == "three");

    require(std::holds_alternative<NoScenarioWait>(
        state.scenarios.instances[0].waitState));
    require(std::holds_alternative<NoScenarioWait>(
        state.scenarios.instances[1].waitState));
    require(std::holds_alternative<EventWait>(
        state.scenarios.instances[2].waitState));
}

void testZeroBudgetDefersEverything()
{
    GameState state;
    state.scenarios.instances.push_back(makeInstance("one"));
    const std::vector<ScenarioResumeRequest> ready = {
        {"one", "resumed", ScenarioResumeReason::Event, "continue"}
    };

    const auto result = ScenarioScheduler{}.processReady(state, ready, 0);
    require(result.processed.empty());
    require(result.deferred.size() == 1);
    require(std::holds_alternative<EventWait>(
        state.scenarios.instances.front().waitState));
}

void testDeferredRequestsCanBeSubmittedOnNextPass()
{
    GameState state;
    state.scenarios.instances.push_back(makeInstance("one"));
    state.scenarios.instances.push_back(makeInstance("two"));
    const std::vector<ScenarioResumeRequest> ready = {
        {"one", "resumed", ScenarioResumeReason::Event, "continue"},
        {"two", "resumed", ScenarioResumeReason::Event, "continue"}
    };

    const auto first = ScenarioScheduler{}.processReady(state, ready, 1);
    require(first.processed.size() == 1);
    require(first.deferred.size() == 1);

    const auto second = ScenarioScheduler{}.processReady(
        state, first.deferred, 1);
    require(second.processed.size() == 1);
    require(second.processed.front().succeeded());
    require(second.processed.front().instanceId == "two");
    require(second.deferred.empty());
}

void testInvalidRequestConsumesOneDispatchSlot()
{
    GameState state;
    state.scenarios.instances.push_back(makeInstance("valid"));
    const std::vector<ScenarioResumeRequest> ready = {
        {"missing", "resumed", ScenarioResumeReason::Event, "continue"},
        {"valid", "resumed", ScenarioResumeReason::Event, "continue"}
    };

    const auto result = ScenarioScheduler{}.processReady(state, ready, 1);
    require(result.processed.size() == 1);
    require(result.processed.front().status == ScenarioResumeStatus::InstanceNotFound);
    require(result.deferred.size() == 1);
    require(result.deferred.front().instanceId == "valid");
    require(std::holds_alternative<EventWait>(
        state.scenarios.instances.front().waitState));
}
}

int main()
{
    testDispatchRespectsBudgetAndPreservesOrder();
    testZeroBudgetDefersEverything();
    testDeferredRequestsCanBeSubmittedOnNextPass();
    testInvalidRequestConsumesOneDispatchSlot();
}
