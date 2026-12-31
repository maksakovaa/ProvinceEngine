#include "Engine/Gameplay/Scenarios/ScenarioGraphAnalyzer.h"

#include <cstdlib>
#include <iostream>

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

bool hasCode(const ScenarioGraphAnalysis& analysis, ScenarioGraphDiagnosticCode code)
{
    for (const auto& diagnostic : analysis.diagnostics)
        if (diagnostic.code == code)
            return true;
    return false;
}

void testReachableGraphHasNoWarnings()
{
    ScenarioDefinition definition{
        "intro", 1, {"start", "middle", "finish"},
        ScenarioGraphMetadata{
            {"start"},
            {{"start", "middle"}, {"middle", "finish"}},
            {"finish"}
        }
    };
    const auto analysis = ScenarioGraphAnalyzer{}.analyze(definition);
    require(!analysis.hasWarnings(), "fully connected acyclic graph is clean");
}

void testUnreachableFragmentIsReported()
{
    ScenarioDefinition definition{
        "intro", 1, {"start", "finish", "unused"},
        ScenarioGraphMetadata{
            {"start"}, {{"start", "finish"}}, {"finish"}
        }
    };
    const auto analysis = ScenarioGraphAnalyzer{}.analyze(definition);
    require(hasCode(analysis, ScenarioGraphDiagnosticCode::UnreachableFragment),
            "unreachable fragment reported");
    require(!analysis.hasErrors() && analysis.hasWarnings(), "unreachable fragment is a warning");
}

void testCyclesAndSelfLoopsAreReported()
{
    ScenarioDefinition definition{
        "loop", 1, {"start", "again", "isolated"},
        ScenarioGraphMetadata{
            {"start"},
            {{"start", "again"}, {"again", "start"}, {"again", "again"}},
            {"start"}
        }
    };
    const auto analysis = ScenarioGraphAnalyzer{}.analyze(definition);
    require(hasCode(analysis, ScenarioGraphDiagnosticCode::CycleDetected),
            "cycle detected");
    require(!analysis.hasErrors() && analysis.hasWarnings(), "intentional cycles are warnings");
}

void testInvalidReferencesAndMissingTerminalAreReported()
{
    ScenarioDefinition definition{
        "broken", 1, {"start"},
        ScenarioGraphMetadata{
            {"missing_entry"},
            {{"start", "missing_target"}},
            {"missing_terminal"}
        }
    };
    const auto analysis = ScenarioGraphAnalyzer{}.analyze(definition);
    require(analysis.hasErrors(), "unknown graph references are errors");
    require(hasCode(analysis, ScenarioGraphDiagnosticCode::UnknownEntryFragment),
            "unknown entry reported");
    require(hasCode(analysis, ScenarioGraphDiagnosticCode::UnknownTransitionTarget),
            "unknown edge target reported");
    require(hasCode(analysis, ScenarioGraphDiagnosticCode::UnknownTerminalFragment),
            "unknown terminal reported");
    require(hasCode(analysis, ScenarioGraphDiagnosticCode::NoReachableTerminal),
            "missing reachable terminal reported");
}

void testMissingMetadataIsExplicit()
{
    const ScenarioDefinition definition{"legacy", 1, {"start"}};
    const auto analysis = ScenarioGraphAnalyzer{}.analyze(definition);
    require(analysis.hasWarnings(), "missing metadata is a warning");
    require(hasCode(analysis, ScenarioGraphDiagnosticCode::GraphMetadataMissing),
            "legacy graph metadata absence reported");
}

void testAnalyzeAllRegistryDefinitions()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({
        "intro", 1, {"start", "finish"},
        ScenarioGraphMetadata{{"start"}, {{"start", "finish"}}, {"finish"}}
    }) == ScenarioRegistrationStatus::Registered, "register graph definition");
    require(registry.registerScenario({"legacy", 1, {"entry"}})
        == ScenarioRegistrationStatus::Registered, "register legacy definition");

    const auto analyses = ScenarioGraphAnalyzer{}.analyzeAll(registry);
    require(analyses.size() == 2, "analyze every registered definition");
    require(!analyses[0].hasDiagnostics(), "first graph is valid");
    require(hasCode(analyses[1], ScenarioGraphDiagnosticCode::GraphMetadataMissing),
            "legacy graph reported without failing analysis");
}
}

int main()
{
    testReachableGraphHasNoWarnings();
    testUnreachableFragmentIsReported();
    testCyclesAndSelfLoopsAreReported();
    testInvalidReferencesAndMissingTerminalAreReported();
    testMissingMetadataIsExplicit();
    testAnalyzeAllRegistryDefinitions();
    std::cout << "All ScenarioGraphAnalyzer tests passed.\n";
    return 0;
}
