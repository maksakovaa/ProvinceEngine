# Scenario validation

ScenarioValidationRunner provides a deterministic smoke-test pass for a registered scenario definition.

- Each declared graph entry is executed independently against a copy of the supplied GameState.
- The runner uses the same ScenarioExecutionCoordinator and registered C++ fragment factories as normal gameplay.
- Runtime traces from all entry runs are combined and compared with the declared graph.
- A runtime transition absent from the graph fails validation.
- Declared transitions not observed in a run remain informational: a smoke run does not necessarily cover every branch.
- An external player-choice, event, or game-time wait ends that entry with PartialWaiting. Its trace is retained so the reached wait and continuation can be inspected; the validator does not invent player input or advance game time.
- Instruction budgets bound each entry run. Coroutine failures and invalid runtime states are reported separately.

This is a smoke-test facility, not proof of exhaustive branch coverage. For paths behind external waits, a later extension can add explicit scripted inputs and resume steps.
