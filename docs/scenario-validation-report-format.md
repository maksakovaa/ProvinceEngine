# Scenario validation suite report format

```json
{
  "formatVersion": 1,
  "summary": {
    "scenarioCount": 1,
    "passedCount": 1,
    "partialWaitingCount": 0,
    "invalidDefinitionCount": 0,
    "graphMismatchCount": 0,
    "instructionBudgetExceededCount": 0,
    "runtimeFailedCount": 0,
    "incompleteCoverageCount": 0,
    "allPassed": true
  },
  "scenarios": [
    {
      "scenarioId": "example",
      "version": 1,
      "status": "passed",
      "coverageComplete": true,
      "coverage": {},
      "observedTerminalFragmentIds": ["finish"],
      "missingTerminalFragmentIds": [],
      "graphDiagnostics": [],
      "traceDiagnostics": [],
      "entries": [],
      "trace": []
    }
  ]
}
```

The report is a diagnostic artifact, not a game-save section. `formatVersion`
versions the document independently from save data. Scenario entries include
the validation status, graph and trace diagnostics, per-entry execution
summaries, runtime trace, terminal reachability, and fragment/transition
coverage. The summary contains counts for every validation status.

`GameApplication::exportScenarioValidationSuiteReport()` performs a fresh
offline validation run against isolated copies of the current game state and
writes the JSON document through the common file storage layer. It does not
mutate live scenario state or the live execution trace.

## Loading a baseline report

The engine reads this format through `ScenarioValidationSuiteReportFileStorage::read`
or `GameApplication::loadScenarioValidationSuiteReport`. The loader validates
the format version, required fields, enum names, scenario identities, coverage
details, and aggregate summary. Unsupported format versions are reported
separately from malformed documents. The destination report is changed only
after the complete document has been parsed and validated.

For a CI comparison, save a known-good report as the baseline artifact, then
call `GameApplication::exportScenarioValidationRegressionAgainstBaseline`
with the regression output path and baseline path. The application loads the
baseline, runs validation against the current registered scenario content,
compares the two reports, and writes the regression JSON. A missing, malformed,
or unsupported baseline prevents comparison; it is never treated as an empty
baseline.


## Regression history tracking

`ScenarioValidationHistory` accepts a revision identifier and a regression
comparison against a chosen reference baseline. For meaningful lifecycle tracking,
keep that baseline fixed across the revisions being monitored; compare each new
validation result against the same baseline. It tracks each regression by scenario
identity, regression kind, and subject. Every accepted revision emits lifecycle
events:

- `first_detected` — the regression was seen for the first time;
- `still_present` — it remains in the next comparison;
- `resolved` — it is absent from the next comparison;
- `reappeared` — a previously resolved regression returned.

Each record retains its first-seen revision, last-seen revision, resolution
revision, recurrence count, and active state. Empty and duplicate consecutive
revision identifiers are rejected. The history tracker is deliberately
independent of file storage and CI orchestration; the caller owns the sequence
of reports and the persistence policy.


### Persistent history file

The history JSON uses `formatVersion: 1` and stores `lastRevision`,
`activeIssueCount`, `recordCount`, the complete issue records, and the ordered
lifecycle update stream. The loader validates enum names, required fields,
counts, unique issue identities, revision metadata, and active/resolved state
before replacing an existing history object. Unsupported versions and malformed
documents are rejected without changing the caller's output.

`ScenarioValidationHistoryFileStorage` provides file read/write. At the
application level, `updateScenarioValidationHistoryForRevision` performs the
CI workflow: load the baseline suite report, load existing history when present,
validate the current registered scenarios, compare against the baseline, append
the revision lifecycle events, and persist the updated history. A failed
write restores the in-memory history snapshot.


## CI summary

The final CI artifact is described in [scenario-validation-ci-summary.md](scenario-validation-ci-summary.md).
It combines the current offline suite result with the lifecycle history for the latest
recorded revision. New and reappeared regressions fail the build; existing active
regressions and externally waiting scenarios produce warnings; a fully passing
suite with no active regressions produces a passed result.
