# Scenario validation

`ScenarioValidationRunner` provides deterministic runtime validation for registered scenario definitions.

- Each declared graph entry is executed independently against a copy of the supplied `GameState`.
- The runner uses the same `ScenarioExecutionCoordinator` and registered C++ fragment factories as normal gameplay.
- Runtime traces from all runs are combined and compared with the declared graph.
- A runtime transition absent from the graph fails validation.
- Instruction budgets bound each entry run. Coroutine failures and invalid runtime states are reported separately.
- The original `GameState` is never modified.

## Testing alternative branches

Use `ScenarioValidationOptions::paths` to define named, independent test paths. Every path is run against every declared entry fragment, with a fresh state copy for each run. Each path supplies its own ordered signal batches, so different choices can drive different branches.

For player-choice signals, leave `ScenarioChoiceSelection::instanceId` empty to target the generated validation instance automatically. The choice-set and option IDs remain explicit.

```cpp
ScenarioValidationOptions options;
options.requireCompleteCoverage = true;

ScenarioWaitResolutionInput accept;
accept.choices.push_back({"", "main_choice", "accept"});
options.paths.push_back({"accept_path", {accept}});

ScenarioWaitResolutionInput decline;
decline.choices.push_back({"", "main_choice", "decline"});
options.paths.push_back({"decline_path", {decline}});

const auto result = ScenarioValidationRunner{}.validate(
    definition, registry, initialState, options);
```

The result contains a `ScenarioCoverageReport` aggregated across all paths, per-path/per-entry run results, observed terminal fragment IDs, and terminal IDs that were not reached. `coverageComplete()` is true only when every declared fragment, transition, and terminal fragment was observed. By default, incomplete coverage is reported but does not fail an otherwise valid run. Set `requireCompleteCoverage` to make missing coverage produce `IncompleteCoverage`.

## Scripted external signals

When `paths` is empty, the older `resumeSignals` sequence is treated as one path named `default`. Signal batches are applied in order, one execution cycle per item, only while the entry is suspended:

- `events` resumes matching event waits;
- `choices` resumes matching player-choice waits.

Unused signals are ignored. A signal that does not match the current wait leaves the scenario suspended, allowing the next batch to be tried. The runner continues after a successful resume until the scenario completes, reaches another wait without a matching remaining signal, or exhausts its per-entry instruction budget.

Game-time waits are not advanced automatically; tests that need time progression should prepare the supplied initial state with the intended game time before validation.

## Result statuses

- `Passed`: all tested entries completed and no undeclared runtime transition was observed; complete coverage is also satisfied when required.
- `PartialWaiting`: at least one entry remains suspended after its supplied signal sequence.
- `GraphMismatch`: execution produced a transition absent from the declared graph.
- `InstructionBudgetExceeded`: an entry exhausted its instruction budget.
- `RuntimeFailed`: an entry failed during execution.
- `IncompleteCoverage`: complete fragment, transition, and terminal coverage was required but not achieved.
- `InvalidDefinition`: the definition, graph metadata, factories, path IDs, or options failed validation.
