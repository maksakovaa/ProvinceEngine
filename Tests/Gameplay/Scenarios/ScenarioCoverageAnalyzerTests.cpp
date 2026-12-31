#include "Engine/Gameplay/Scenarios/ScenarioCoverageAnalyzer.h"

#include <cmath>
#include <cstdlib>

namespace
{
void require(bool condition, const char* = "")
{
    if (!condition)
        std::abort();
}

void testFragmentAndTransitionCoverage()
{
    ScenarioDefinition definition{
        "story", 1, {"start", "middle", "finish"},
        ScenarioGraphMetadata{
            {"start"},
            {{"start", "middle"}, {"middle", "finish"}},
            {"finish"}
        }
    };
    ScenarioExecutionTrace trace{
        {ScenarioTraceEventKind::Continue, "one", "story", 1, "start",
         "story", 1, "middle"},
        {ScenarioTraceEventKind::Continue, "one", "story", 1, "middle",
         "story", 1, "finish"},
        {ScenarioTraceEventKind::Complete, "one", "story", 1, "finish"}
    };

    const auto report = ScenarioCoverageAnalyzer{}.analyze(definition, trace);
    require(report.totalFragmentCount == 3 && report.observedFragmentCount == 3,
            "all three fragments executed");
    require(report.totalTransitionCount == 2 && report.observedTransitionCount == 2,
            "both declared transitions observed");
    require(std::abs(report.fragmentCoveragePercent - 100.0) < 0.001,
            "fragment coverage is one hundred percent");
    require(std::abs(report.transitionCoveragePercent - 100.0) < 0.001,
            "transition coverage is one hundred percent");
}

void testUnobservedFragmentsAndTransitionsRemainVisible()
{
    ScenarioDefinition definition{
        "story", 1, {"start", "left", "right", "finish"},
        ScenarioGraphMetadata{
            {"start"},
            {{"start", "left"}, {"start", "right"}, {"left", "finish"}},
            {"finish"}
        }
    };
    ScenarioExecutionTrace trace{
        {ScenarioTraceEventKind::Continue, "one", "story", 1, "start",
         "story", 1, "left"},
        {ScenarioTraceEventKind::Complete, "one", "story", 1, "left"}
    };

    const auto report = ScenarioCoverageAnalyzer{}.analyze(definition, trace);
    require(report.observedFragmentCount == 2 && report.totalFragmentCount == 4,
            "only source fragments actually executed are covered");
    require(report.observedTransitionCount == 1 && report.totalTransitionCount == 3,
            "only observed declared transitions are covered");
    require(!report.fragments[1].observed() || !report.fragments[2].observed(),
            "at least one branch remains unobserved");
}

void testWaitContinuationCountsAsTransition()
{
    ScenarioDefinition definition{
        "story", 1, {"start", "resume"},
        ScenarioGraphMetadata{{"start"}, {{"start", "resume"}}, {"resume"}}
    };
    ScenarioExecutionTrace trace{
        {ScenarioTraceEventKind::WaitForChoice, "one", "story", 1, "start",
         "story", 1, "resume", "choices"}
    };

    const auto report = ScenarioCoverageAnalyzer{}.analyze(definition, trace);
    require(report.observedTransitionCount == 1,
            "choice wait continuation contributes to transition coverage");
    require(report.observedFragmentCount == 1,
            "resume fragment is not counted until it actually executes");
}

void testOtherScenarioAndVersionAreIgnored()
{
    ScenarioDefinition definition{
        "story", 1, {"start", "finish"},
        ScenarioGraphMetadata{{"start"}, {{"start", "finish"}}, {"finish"}}
    };
    ScenarioExecutionTrace trace{
        {ScenarioTraceEventKind::Continue, "one", "story", 2, "start",
         "story", 2, "finish"},
        {ScenarioTraceEventKind::Continue, "two", "other", 1, "start",
         "other", 1, "finish"}
    };

    const auto report = ScenarioCoverageAnalyzer{}.analyze(definition, trace);
    require(report.observedFragmentCount == 0
                && report.observedTransitionCount == 0,
            "trace from another scenario or version is excluded");
}

void testAnalyzeAllUsesRegisteredDefinitions()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "first", 1, {"entry"},
        ScenarioGraphMetadata{{"entry"}, {}, {"entry"}}
    }) == ScenarioRegistrationStatus::Registered, "first registered");
    require(registry.registerScenario({
        "second", 1, {"entry"},
        ScenarioGraphMetadata{{"entry"}, {}, {"entry"}}
    }) == ScenarioRegistrationStatus::Registered, "second registered");

    ScenarioExecutionTrace trace{
        {ScenarioTraceEventKind::Complete, "one", "second", 1, "entry"}
    };
    const auto reports = ScenarioCoverageAnalyzer{}.analyzeAll(registry, trace);
    require(reports.size() == 2, "one report per registered scenario version");
    require(reports[0].scenarioId == "first" && reports[0].observedFragmentCount == 0,
            "first scenario has no observations");
    require(reports[1].scenarioId == "second" && reports[1].observedFragmentCount == 1,
            "second scenario fragment is observed");
}

void testMissingGraphStillReportsFragmentCoverage()
{
    ScenarioDefinition definition{"story", 1, {"start", "finish"}};
    ScenarioExecutionTrace trace{
        {ScenarioTraceEventKind::Complete, "one", "story", 1, "start"}
    };

    const auto report = ScenarioCoverageAnalyzer{}.analyze(definition, trace);
    require(report.observedFragmentCount == 1 && report.totalFragmentCount == 2,
            "fragment coverage does not require graph metadata");
    require(report.totalTransitionCount == 0 && report.transitionCoveragePercent == 0.0,
            "transition coverage is zero when no graph is declared");
}
}

int main()
{
    testFragmentAndTransitionCoverage();
    testUnobservedFragmentsAndTransitionsRemainVisible();
    testWaitContinuationCountsAsTransition();
    testOtherScenarioAndVersionAreIgnored();
    testAnalyzeAllUsesRegisteredDefinitions();
    testMissingGraphStillReportsFragmentCoverage();
}
