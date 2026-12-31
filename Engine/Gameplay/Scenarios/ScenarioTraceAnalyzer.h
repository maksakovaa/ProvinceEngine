#pragma once

#include "ScenarioExecutionTrace.h"
#include "ScenarioRegistry.h"

#include <cstddef>
#include <string>
#include <vector>

enum class ScenarioTraceDiagnosticCode
{
    ObservedTransitionNotDeclared,
    DeclaredTransitionNotObserved,
    ObservedCall,
    ObservedReturn,
    ObservedWait,
    ObservedCompletion
};

struct ScenarioTraceDiagnostic
{
    ScenarioTraceDiagnosticCode code =
        ScenarioTraceDiagnosticCode::ObservedTransitionNotDeclared;
    std::string fromFragmentId;
    std::string toFragmentId;
    std::size_t observationCount = 0;
    std::string message;
};

struct ScenarioTraceComparison
{
    std::string scenarioId;
    std::uint32_t version = 0;
    std::size_t ordinaryTransitionsObserved = 0;
    std::size_t callsObserved = 0;
    std::size_t returnsObserved = 0;
    std::size_t waitsObserved = 0;
    std::size_t completionsObserved = 0;
    std::vector<ScenarioTraceDiagnostic> diagnostics;
};

class ScenarioTraceAnalyzer final
{
public:
    ScenarioTraceComparison compare(
        const ScenarioDefinition& definition,
        const ScenarioExecutionTrace& trace) const;
};
