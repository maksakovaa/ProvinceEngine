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


## Unified CI operation

Use one call to validate, compare against the baseline, update persisted lifecycle
history, and export the final summary:

```cpp
const auto result = application.runScenarioValidationCi(
    revision,
    baselineReportPath,
    historyPath,
    summaryPath,
    256,   // instruction budget per entry
    256,   // maximum generated paths per scenario
    false  // require complete coverage
);

if (!result.completed()) {
    // Inspect result.status and result.message: an input, read, history,
    // or summary artifact operation failed.
} else if (!result.ciPassed()) {
    // The operation completed, but result.summary.status is warnings or failed.
}
```

The operation runs the validation suite exactly once and returns the detailed
suite, regression comparison, CI summary, and both file-operation results.
A completed operation is not necessarily a passing CI result.

The baseline must be a previously exported validation-suite JSON report.
If the history file does not exist, a new history is started. If it exists,
it is loaded and validated before the new revision is recorded.

History is written before the separate summary artifact. If history writing
fails, the in-memory history is not changed. If summary writing fails after
history succeeds, the history remains committed and the in-memory state stays
aligned with it; the result is SummaryWriteFailed and contains the successful
history write result. The two independent files cannot be committed as one
filesystem transaction.
