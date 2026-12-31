#pragma once

#include "ScenarioRegistry.h"

#include <cstdint>
#include <string>
#include <vector>

enum class ScenarioGraphDiagnosticCode
{
    GraphMetadataMissing,
    UnknownEntryFragment,
    UnknownTransitionSource,
    UnknownTransitionTarget,
    UnknownTerminalFragment,
    UnreachableFragment,
    CycleDetected,
    NoReachableTerminal
};

struct ScenarioGraphDiagnostic
{
    ScenarioGraphDiagnosticCode code =
        ScenarioGraphDiagnosticCode::GraphMetadataMissing;
    std::vector<std::string> fragmentIds;
    std::string message;
};

struct ScenarioGraphAnalysis
{
    std::string scenarioId;
    std::uint32_t version = 0;
    std::vector<ScenarioGraphDiagnostic> diagnostics;

    bool hasErrors() const noexcept;
    bool hasWarnings() const noexcept;
    bool hasDiagnostics() const noexcept { return !diagnostics.empty(); }
};

class ScenarioGraphAnalyzer final
{
public:
    ScenarioGraphAnalysis analyze(const ScenarioDefinition& definition) const;
    std::vector<ScenarioGraphAnalysis> analyzeAll(
        const ScenarioRegistry& registry) const;
};
