#include "Engine/Gameplay/Scenarios/ScenarioGraphPathGenerator.h"

#include <cstdlib>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

ScenarioDefinition branchingDefinition()
{
    return {
        "branching", 1,
        {"start", "decision", "accepted", "declined", "orphan"},
        ScenarioGraphMetadata{
            {"start"},
            {{"start", "decision"}, {"decision", "accepted"},
             {"decision", "declined"}},
            {"accepted", "declined"}}
    };
}

void testGeneratesDeterministicPathForEveryEdgeAndTerminal()
{
    const auto result = ScenarioGraphPathGenerator{}.generate(branchingDefinition());
    require(result.succeeded());
    require(!result.truncated);
    require(result.paths.size() == 5);
    require(result.unreachableTransitions.empty());
    require(result.unreachableTerminalFragmentIds.empty());
    require(result.paths[0].pathId == "auto/start/0/edge/0/variant/0");
    require(result.paths[1].pathId == "auto/start/0/edge/1/variant/0");
    require(result.paths[2].pathId == "auto/start/0/edge/2/variant/0");
    require(result.paths[3].pathId == "auto/start/0/terminal/0/variant/0");
    require(result.paths[4].pathId == "auto/start/0/terminal/1/variant/0");
}

void testTransitionBindingsBecomeOrderedResumeSignals()
{
    ScenarioWaitResolutionInput first;
    first.events.push_back("door_opened");
    ScenarioWaitResolutionInput second;
    second.choices.push_back({"", "main_choice", "accept"});
    const std::vector<ScenarioTransitionSignal> bindings{
        {"start", "decision", first},
        {"decision", "accepted", second}
    };

    const auto result = ScenarioGraphPathGenerator{}.generate(
        branchingDefinition(), bindings);
    require(result.succeeded());
    require(result.paths[0].resumeSignals.size() == 1);
    require(result.paths[0].resumeSignals[0].events.front() == "door_opened");
    require(result.paths[1].resumeSignals.size() == 2);
    require(result.paths[1].resumeSignals[0].events.front() == "door_opened");
    require(result.paths[1].resumeSignals[1].choices.front().optionId == "accept");
}

void testPathsAreScopedToTheirEntryFragment()
{
    auto definition = branchingDefinition();
    definition.graph->entryFragmentIds = {"start", "accepted"};
    const auto result = ScenarioGraphPathGenerator{}.generate(definition);
    require(result.succeeded());
    bool foundAcceptedEntry = false;
    for (const auto& path : result.paths)
    {
        if (path.pathId.find("auto/accepted/1/") == 0)
        {
            foundAcceptedEntry = true;
            require(path.entryFragmentId == "accepted");
        }
    }
    require(foundAcceptedEntry);
    require(result.unreachableTerminalFragmentIds.empty());
}

void testReportsUnreachableEdgesAndTerminals()
{
    auto definition = branchingDefinition();
    definition.graph->transitions.push_back({"orphan", "declined"});
    definition.graph->terminalFragmentIds.push_back("orphan");
    const auto result = ScenarioGraphPathGenerator{}.generate(definition);
    require(result.succeeded());
    require(result.unreachableTransitions.size() == 1);
    require(result.unreachableTransitions.front().fromFragmentId == "orphan");
    require(result.unreachableTerminalFragmentIds.size() == 1);
    require(result.unreachableTerminalFragmentIds.front() == "orphan");
}

void testRejectsUnknownSignalBindingsAndGeneratesAlternatives()
{
    ScenarioWaitResolutionInput signal;
    signal.events.push_back("event");
    const auto unknown = ScenarioGraphPathGenerator{}.generate(
        branchingDefinition(), {{"missing", "edge", signal}});
    require(!unknown.succeeded());

    ScenarioWaitResolutionInput accept;
    accept.choices.push_back({"", "main_choice", "accept"});
    ScenarioWaitResolutionInput decline;
    decline.choices.push_back({"", "main_choice", "decline"});
    const auto alternatives = ScenarioGraphPathGenerator{}.generate(
        branchingDefinition(),
        {{"start", "decision", accept}, {"start", "decision", decline}});
    require(alternatives.succeeded());
    require(alternatives.paths.size() == 10);
    require(alternatives.paths[0].resumeSignals.front().choices.front().optionId == "accept");
    require(alternatives.paths[1].resumeSignals.front().choices.front().optionId == "decline");
}

void testPathLimitIsExplicit()
{
    const auto result = ScenarioGraphPathGenerator{}.generate(
        branchingDefinition(), {}, 2);
    require(result.succeeded());
    require(result.paths.size() == 2);
    require(result.truncated);
}

void testRejectsZeroPathLimitAndInvalidGraph()
{
    const auto zero = ScenarioGraphPathGenerator{}.generate(
        branchingDefinition(), {}, 0);
    require(!zero.succeeded());
    auto invalid = branchingDefinition();
    invalid.graph->entryFragmentIds = {"missing"};
    require(!ScenarioGraphPathGenerator{}.generate(invalid).succeeded());
}
}

int main()
{
    testGeneratesDeterministicPathForEveryEdgeAndTerminal();
    testTransitionBindingsBecomeOrderedResumeSignals();
    testPathsAreScopedToTheirEntryFragment();
    testReportsUnreachableEdgesAndTerminals();
    testRejectsUnknownSignalBindingsAndGeneratesAlternatives();
    testPathLimitIsExplicit();
    testRejectsZeroPathLimitAndInvalidGraph();
}
