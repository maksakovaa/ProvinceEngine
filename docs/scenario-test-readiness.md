# Scenario test readiness report

`ScenarioTestReadinessAnalyzer` checks whether a generated graph-validation plan is structurally ready to run.

Transitions may declare `"requiresSignal": true` in JSON. This is explicit metadata: the engine does not infer external waits from fragment IDs or C++ factory names. Existing transitions default to `false`, preserving schema-v1 compatibility.

The analyzer reports:
- fragments without registered C++ factories;
- required-signal transitions without at least one test signal binding;
- transitions and terminal fragments unreachable from graph entries;
- cycles as non-blocking warnings (they may be intentional);
- empty generated plans and path-limit truncation.

A report is `Ready` only when there are no blocking issues. `Ready` means the plan is structurally complete according to declared metadata; it does not prove that factories actually produce the declared transitions. Run the generated paths through `ScenarioValidationRunner` to verify runtime behavior.

Example transition metadata:

```json
{
  "from": "decision",
  "to": "accepted",
  "requiresSignal": true
}
```

Example analysis:

```cpp
const auto generated = ScenarioGraphPathGenerator{}.generate(
    definition, signalBindings);

const auto readiness = ScenarioTestReadinessAnalyzer{}.analyze(
    definition, registry, signalBindings, generated);

if (!readiness.ready()) {
    // Inspect readiness.issues and add factories, signal bindings,
    // or correct unreachable graph metadata before running validation.
}
```
