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