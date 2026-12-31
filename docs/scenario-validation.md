# Scenario validation

`ScenarioValidationRunner` provides a deterministic smoke-test pass for a registered scenario definition.

- Each declared graph entry is executed independently against a copy of the supplied `GameState`.
- The runner uses the same `ScenarioExecutionCoordinator` and registered C++ fragment factories as normal gameplay.
- Runtime traces from all entry runs are combined and compared with the declared graph.
- A runtime transition absent from the graph fails validation.
- Declared transitions not observed in a run remain informational: a smoke run does not necessarily cover every branch.
- Instruction budgets bound each entry run. Coroutine failures and invalid runtime states are reported separately.

## Scripted external signals

`ScenarioValidationOptions::resumeSignals` is an ordered list of deterministic signal batches. Each batch is submitted as one execution cycle while the entry is waiting:

- `events` resumes matching event waits;
- `choices` resumes matching player-choice waits using the generated validation instance ID, choice-set ID, and option ID.

Signals are applied only after the scenario reaches a wait. Unused signals are ignored. A signal that does not match the current wait leaves the scenario suspended, allowing the next batch to be tried.

```cpp
ScenarioValidationOptions options;
ScenarioWaitResolutionInput doorOpened;
doorOpened.events.push_back("door_opened");
options.resumeSignals.push_back(doorOpened);

const auto result = ScenarioValidationRunner{}.validate(
    definition, registry, initialState, options);
```

The runner continues after a successful resume until the scenario completes, reaches another wait without a matching remaining signal, or exhausts its per-entry instruction budget.

## Result statuses

- `Passed`: all tested entries completed and no undeclared runtime transition was observed.
- `PartialWaiting`: at least one entry remains suspended after the supplied signal sequence.
- `GraphMismatch`: execution produced a transition absent from the declared graph.
- `InstructionBudgetExceeded`: an entry exhausted its instruction budget.
- `RuntimeFailed`: an entry failed during execution.
- `InvalidDefinition`: the definition, graph metadata, factories, or options failed validation.

The returned per-entry and aggregate traces include all execution cycles, including resumed portions. Game-time waits are not advanced automatically; tests that need time progression should prepare the supplied initial state with the intended game time before validation.
