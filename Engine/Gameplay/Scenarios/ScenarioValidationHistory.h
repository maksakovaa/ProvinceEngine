#pragma once

#include "ScenarioValidationRegressionAnalyzer.h"

#include <cstddef>
#include <string>
#include <vector>

enum class ScenarioValidationHistoryEvent
{
    FirstDetected,
    StillPresent,
    Resolved,
    Reappeared
};

struct ScenarioValidationHistoryRecord
{
    ScenarioValidationRegression regression;
    std::string firstSeenRevision;
    std::string lastSeenRevision;
    std::string resolvedRevision;
    std::size_t recurrenceCount = 0;
    bool active = false;
};

struct ScenarioValidationHistoryUpdate
{
    std::string revision;
    ScenarioValidationHistoryEvent event =
        ScenarioValidationHistoryEvent::FirstDetected;
    ScenarioValidationRegression regression;
};

class ScenarioValidationHistory final
{
public:
    bool record(std::string revision,
                const ScenarioValidationRegressionReport& comparison);

    const std::vector<ScenarioValidationHistoryRecord>& records() const noexcept
    {
        return m_records;
    }
    const std::vector<ScenarioValidationHistoryUpdate>& updates() const noexcept
    {
        return m_updates;
    }
    std::size_t activeIssueCount() const noexcept;
    const std::string& lastRevision() const noexcept { return m_lastRevision; }
    bool restore(std::vector<ScenarioValidationHistoryRecord> records,
                 std::vector<ScenarioValidationHistoryUpdate> updates,
                 std::string lastRevision);
    void clear() noexcept;

private:
    std::vector<ScenarioValidationHistoryRecord> m_records;
    std::vector<ScenarioValidationHistoryUpdate> m_updates;
    std::string m_lastRevision;
};
