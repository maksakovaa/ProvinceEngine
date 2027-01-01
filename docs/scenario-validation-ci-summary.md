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

GameApplication::exportScenarioValidationCiSummary remains available for
summary-only export when history has already been updated separately.
For the complete lifecycle, prefer runScenarioValidationCi below.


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


## GitHub Actions

The repository workflow `.github/workflows/ci.yml` runs on pushes, pull
requests, and manual dispatch. It builds SDL3, configures and builds
ProvinceEngine, runs the GameApplication scenario-validation integration tests,
then runs the complete CTest suite. JUnit XML and CTest logs are uploaded as
the `province-engine-ci-reports` artifact even when a test fails.

The integration test exercises `runScenarioValidationCi`, including clean
baseline success, persisted history, duplicate revisions, invalid baseline and
history, and summary-write failure. The workflow therefore verifies the CI
orchestration contract as part of every build.

**Runtime scenario JSON publication is not enabled yet.** The current game
entry point does not configure a production scenario definition file or register
production C++ fragment factories; there is no checked-in scenario catalog or
baseline report in the repository. Running the application-level validator
against that empty registry would correctly produce a failed/empty suite, so
the workflow does not fabricate a passing scenario report. Once real scenario
definitions, factory registration, and a reviewed baseline are added, the
workflow can invoke `runScenarioValidationCi` with the commit SHA as revision
and upload the generated validation, history, and summary JSON files. Until
then, the published artifact contains the build/test reports, while scenario
CI behavior is covered by the dedicated integration test.
