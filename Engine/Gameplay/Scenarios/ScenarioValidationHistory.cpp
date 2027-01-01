#include "ScenarioValidationHistory.h"

#include <algorithm>
#include <set>
#include <tuple>
#include <utility>

namespace
{
using Key = std::tuple<std::string, std::uint32_t,
                       ScenarioValidationRegressionKind, std::string>;

Key keyOf(const ScenarioValidationRegression& item)
{
    return {item.scenarioId, item.version, item.kind, item.subject};
}

bool isRegression(ScenarioValidationRegressionKind kind)
{
    switch (kind)
    {
    case ScenarioValidationRegressionKind::ScenarioRemoved:
    case ScenarioValidationRegressionKind::StatusWorsened:
    case ScenarioValidationRegressionKind::FragmentCoverageDecreased:
    case ScenarioValidationRegressionKind::TransitionCoverageDecreased:
    case ScenarioValidationRegressionKind::FragmentNoLongerObserved:
    case ScenarioValidationRegressionKind::TransitionNoLongerObserved:
    case ScenarioValidationRegressionKind::NewGraphDiagnostic:
        return true;
    case ScenarioValidationRegressionKind::ScenarioAdded:
    case ScenarioValidationRegressionKind::StatusImproved:
    case ScenarioValidationRegressionKind::ResolvedGraphDiagnostic:
        return false;
    }
    return false;
}
}

bool ScenarioValidationHistory::record(
    std::string revision,
    const ScenarioValidationRegressionReport& comparison)
{
    if (revision.empty() || (!m_lastRevision.empty() && revision == m_lastRevision))
        return false;

    std::set<Key> current;
    for (const auto& regression : comparison.regressions)
        if (isRegression(regression.kind))
            current.insert(keyOf(regression));

    for (auto& record : m_records)
    {
        const auto key = keyOf(record.regression);
        if (record.active && !current.contains(key))
        {
            record.active = false;
            record.resolvedRevision = revision;
            m_updates.push_back({revision, ScenarioValidationHistoryEvent::Resolved,
                                 record.regression});
        }
    }

    for (const auto& regression : comparison.regressions)
    {
        if (!isRegression(regression.kind))
            continue;

        const auto key = keyOf(regression);
        auto found = std::find_if(m_records.begin(), m_records.end(),
            [&](const ScenarioValidationHistoryRecord& item)
            {
                return keyOf(item.regression) == key;
            });

        if (found == m_records.end())
        {
            m_records.push_back({regression, revision, revision, {}, 1, true});
            m_updates.push_back({revision, ScenarioValidationHistoryEvent::FirstDetected,
                                 regression});
        }
        else if (!found->active)
        {
            found->active = true;
            found->lastSeenRevision = revision;
            found->resolvedRevision.clear();
            ++found->recurrenceCount;
            found->regression = regression;
            m_updates.push_back({revision, ScenarioValidationHistoryEvent::Reappeared,
                                 regression});
        }
        else
        {
            found->lastSeenRevision = revision;
            found->regression = regression;
            m_updates.push_back({revision, ScenarioValidationHistoryEvent::StillPresent,
                                 regression});
        }
    }

    m_lastRevision = std::move(revision);
    return true;
}

std::size_t ScenarioValidationHistory::activeIssueCount() const noexcept
{
    return static_cast<std::size_t>(std::count_if(
        m_records.begin(), m_records.end(),
        [](const ScenarioValidationHistoryRecord& item) { return item.active; }));
}

void ScenarioValidationHistory::clear() noexcept
{
    m_records.clear();
    m_updates.clear();
    m_lastRevision.clear();
}
