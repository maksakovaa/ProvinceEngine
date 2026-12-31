#pragma once

#include "ScenarioExecutionTrace.h"
#include "ScenarioRegistry.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct ScenarioFragmentCoverage
{
    std::string fragmentId;
    std::size_t executionCount = 0;

    bool observed() const noexcept { return executionCount > 0; }
};

struct ScenarioTransitionCoverage
{
    std::string fromFragmentId;
    std::string toFragmentId;
    std::size_t executionCount = 0;

    bool observed() const noexcept { return executionCount > 0; }
};

struct ScenarioCoverageReport
{
    std::string scenarioId;
    std::uint32_t version = 0;
    std::vector<ScenarioFragmentCoverage> fragments;
    std::vector<ScenarioTransitionCoverage> transitions;
    std::size_t observedFragmentCount = 0;
    std::size_t totalFragmentCount = 0;
    std::size_t observedTransitionCount = 0;
    std::size_t totalTransitionCount = 0;
    double fragmentCoveragePercent = 0.0;
    double transitionCoveragePercent = 0.0;
};

class ScenarioCoverageAnalyzer final
{
public:
    ScenarioCoverageReport analyze(
        const ScenarioDefinition& definition,
        const ScenarioExecutionTrace& trace) const;

    std::vector<ScenarioCoverageReport> analyzeAll(
        const ScenarioRegistry& registry,
        const ScenarioExecutionTrace& trace) const;
};
