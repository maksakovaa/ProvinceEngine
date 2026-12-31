#pragma once

#include "ScenarioGraphPathGenerator.h"
#include "ScenarioGraphAnalyzer.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

enum class ScenarioTestReadinessIssueCode
{
    MissingFragmentFactory,
    MissingSignalBinding,
    UnreachableTransition,
    UnreachableTerminal,
    CycleDetected,
    NoGeneratedPaths,
    PathGenerationTruncated,
    GraphDiagnostic
};

struct ScenarioTestReadinessIssue
{
    ScenarioTestReadinessIssueCode code =
        ScenarioTestReadinessIssueCode::GraphDiagnostic;
    std::vector<std::string> fragmentIds;
    std::string message;
    bool blocking = true;
};

enum class ScenarioTestReadinessStatus
{
    Ready,
    Incomplete,
    InvalidInput
};

struct ScenarioTestReadinessReport
{
    ScenarioTestReadinessStatus status =
        ScenarioTestReadinessStatus::InvalidInput;
    std::string scenarioId;
    std::uint32_t version = 0;
    std::size_t declaredFragmentCount = 0;
    std::size_t registeredFactoryCount = 0;
    std::size_t requiredSignalTransitionCount = 0;
    std::size_t boundSignalTransitionCount = 0;
    std::size_t generatedPathCount = 0;
    std::vector<ScenarioTestReadinessIssue> issues;

    bool ready() const noexcept
    {
        return status == ScenarioTestReadinessStatus::Ready;
    }

    bool hasBlockingIssues() const noexcept;
};

class ScenarioTestReadinessAnalyzer final
{
public:
    ScenarioTestReadinessReport analyze(
        const ScenarioDefinition& definition,
        const ScenarioRegistry& registry,
        const std::vector<ScenarioTransitionSignal>& signals,
        const ScenarioGraphPathGenerationResult& generation) const;
};
