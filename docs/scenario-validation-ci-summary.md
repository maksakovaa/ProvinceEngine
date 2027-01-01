# Scenario validation CI summary

```json
{
  "formatVersion": 1,
  "revision": "build-42",
  "status": "warnings",
  "summary": {
    "scenarioCount": 12,
    "passedCount": 11,
    "partialWaitingCount": 1,
    "failedScenarioCount": 0,
    "activeIssueCount": 2
  },
  "regressions": {
    "new": [],
    "active": [],
    "resolved": [],
    "reappeared": []
  }
}
```

ScenarioValidationCiSummaryAnalyzer combines the latest revision's validation
suite and lifecycle history.

Status policy:
- failed: an invalid/failed validation result, incomplete coverage, an empty
  suite, a newly detected regression, or a reappeared regression;
- warnings: no current validation failure or new regression, but an existing
  regression remains active or one or more scenarios are waiting for external input;
- passed: every scenario passed and no regression remains active.

The summary separates regressions first detected in the current revision,
all currently active regressions, regressions resolved in the current revision,
and regressions that reappeared. A persistent issue is included in active,
but does not by itself fail the build.

GameApplication::exportScenarioValidationCiSummary runs a fresh offline
validation and writes the resulting summary. The revision is taken from the
loaded/recorded ScenarioValidationHistory; therefore update the history for
the current revision before exporting the CI summary.
