#include "Engine/Gameplay/Scenarios/ScenarioTraceAnalyzer.h"

#include <cstdlib>

namespace
{
void require(bool condition, const char* = "")
{
    if (!condition)
        std::abort();
}

void testObservedAndMissingTransitionsAreCompared()
{
    ScenarioDefinition definition{
        "story", 1, {"start", "choice", "finish"},
        ScenarioGraphMetadata{
            {"start"},
            {{"start", "choice"}, {"choice", "finish"}},
            {"finish"}
        }
    };
    ScenarioExecutionTrace trace{
        {ScenarioTraceEventKind::Continue, "one", "story", 1, "start",
         "story", 1, "choice"},
        {ScenarioTraceEventKind::WaitForEvent, "one", "story", 1, "choice",
         "story", 1, "finish", "door_opened"}
    };
    const auto comparison = ScenarioTraceAnalyzer{}.compare(definition, trace);
    require(comparison.transitionsObserved == 2,
            "continue and wait continuation are ordinary graph edges");
    require(comparison.waitsObserved == 1, "wait counted separately");
    require(comparison.diagnostics.empty(),
            "observed transitions match declared graph");
}

void testUndeclaredObservedTransitionIsReported()
{
    ScenarioDefinition definition{
        "story", 1, {"start", "finish", "unexpected"},
        ScenarioGraphMetadata{
            {"start"}, {{"start", "finish"}}, {"finish"}
        }
    };
    ScenarioExecutionTrace trace{
        {ScenarioTraceEventKind::Continue, "one", "story", 1, "start",
         "story", 1, "unexpected"}
    };
    const auto comparison = ScenarioTraceAnalyzer{}.compare(definition, trace);
    require(comparison.diagnostics.size() == 2,
            "one unexpected edge and one unobserved declaration reported");
    require(comparison.diagnostics[0].code
                == ScenarioTraceDiagnosticCode::ObservedTransitionNotDeclared,
            "unexpected runtime edge is identified");
}

void testCallReturnAndCompletionAreNotOrdinaryEdges()
{
    ScenarioDefinition definition{
        "story", 1, {"start", "after_call"},
        ScenarioGraphMetadata{{"start"}, {}, {"after_call"}}
    };
    ScenarioExecutionTrace trace{
        {ScenarioTraceEventKind::Call, "one", "story", 1, "start",
         "helpers", 2, "work", "after_call"},
        {ScenarioTraceEventKind::Return, "one", "helpers", 2, "work",
         "story", 1, "after_call"},
        {ScenarioTraceEventKind::Complete, "one", "story", 1, "after_call"}
    };
    const auto comparison = ScenarioTraceAnalyzer{}.compare(definition, trace);
    require(comparison.transitionsObserved == 0,
            "calls and returns are excluded from ordinary edges");
    require(comparison.callsObserved == 1 && comparison.returnsObserved == 1,
            "calls and returns are attributed to their caller/callee scenarios");
    require(comparison.completionsObserved == 1,
            "completion is counted separately");
}

void testTraceForOtherScenarioVersionIsIgnored()
{
    ScenarioDefinition definition{"story", 1, {"start", "finish"},
        ScenarioGraphMetadata{{"start"}, {{"start", "finish"}}, {"finish"}}};
    ScenarioExecutionTrace trace{
        {ScenarioTraceEventKind::Continue, "one", "story", 2, "start",
         "story", 2, "finish"}
    };
    const auto comparison = ScenarioTraceAnalyzer{}.compare(definition, trace);
    require(comparison.transitionsObserved == 0,
            "different scenario version is ignored");
    require(comparison.diagnostics.size() == 1
                && comparison.diagnostics.front().code
                    == ScenarioTraceDiagnosticCode::DeclaredTransitionNotObserved,
            "unobserved declared edge remains a diagnostic");
}
}

int main()
{
    testObservedAndMissingTransitionsAreCompared();
    testUndeclaredObservedTransitionIsReported();
    testCallReturnAndCompletionAreNotOrdinaryEdges();
    testTraceForOtherScenarioVersionIsIgnored();
}
