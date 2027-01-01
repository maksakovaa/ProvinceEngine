# Scenario validation regression report

The regression analyzer compares two `ScenarioValidationSuiteReport` values.
Scenario identity is the exact pair `(scenarioId, version)`.

Detected changes include:
- scenarios added to or removed from the current report;
- worsened or improved validation status;
- lower fragment or transition coverage;
- previously observed fragments or transitions no longer observed;
- new or resolved static graph diagnostics.

Only harmful changes make `hasRegressions` true. Positive changes are still
retained in the report so CI output explains both regressions and improvements.

The JSON document uses `formatVersion: 1`, includes baseline/current scenario
counts, `changeCount`, `hasRegressions`, and a list of typed changes. It is a
diagnostic artifact and is not stored inside game-save data.

`GameApplication::compareScenarioValidationReports()` compares supplied
baseline and current reports. `exportScenarioValidationRegressionReport()`
writes the comparison as JSON. The baseline report should be retained as a CI
artifact and supplied on the next run.