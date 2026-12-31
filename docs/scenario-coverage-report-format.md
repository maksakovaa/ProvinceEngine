# Scenario coverage report JSON

Coverage reports are diagnostic artifacts, not game-save sections. They can be generated from `ScenarioCoverageAnalyzer` results and exported with `ScenarioCoverageJsonExporter::exportReports`.

## Root document

```json
{
  "formatVersion": 1,
  "reports": []
}
```

Each report is identified by `scenarioId` and `version`. It contains aggregate counts and percentages, plus per-fragment and per-transition execution counts.

## Example

```json
{
  "formatVersion": 1,
  "reports": [
    {
      "scenarioId": "intro",
      "version": 1,
      "observedFragmentCount": 2,
      "totalFragmentCount": 3,
      "fragmentCoveragePercent": 66.6666666667,
      "observedTransitionCount": 1,
      "totalTransitionCount": 2,
      "transitionCoveragePercent": 50.0,
      "fragments": [
        {"id": "start", "executionCount": 1, "observed": true},
        {"id": "left", "executionCount": 1, "observed": true},
        {"id": "right", "executionCount": 0, "observed": false}
      ],
      "transitions": [
        {"from": "start", "to": "left", "executionCount": 1, "observed": true},
        {"from": "start", "to": "right", "executionCount": 0, "observed": false}
      ]
    }
  ]
}
```

## Reading and validation

`readReports` accepts only format version 1. It rejects malformed JSON, unknown fields, duplicate scenario/version pairs, duplicate fragment IDs or edges, invalid numeric values, and aggregate counts or observation flags inconsistent with the detailed entries. The reader returns all reports only when the complete document is valid.

A fragment or transition with `observed: false` was not seen in the supplied execution trace. This is not proof that it is unreachable.

## File storage

`ScenarioCoverageReportFileStorage` writes and reads this diagnostic document at an explicit filesystem path. It is independent of `SaveSystem` and never modifies game state or save slots.

Writes reuse the engine's atomic file-storage implementation: the complete JSON document is written to a temporary file beside the target, then renamed over the target. A failed write does not replace the previous report. The service creates missing parent directories.

Read results distinguish file access failures, malformed JSON, and structurally invalid report documents. A failed read returns no partial reports.

## GameApplication integration

`GameApplication::exportScenarioCoverageReport(path)` calculates a fresh coverage snapshot from the application's registered scenario definitions and cumulative execution trace, then writes it to the supplied path. The operation returns `ScenarioCoverageFileResult`, so callers can inspect `succeeded()`, `status`, and `message`. It does not require save-system initialization and does not create or modify game save slots.
