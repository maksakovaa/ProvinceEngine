# Scenario definition JSON format

Scenario JSON files contain declarative metadata. They do not contain executable
instructions, C++ expressions, or coroutine bodies.

## Version 1

```json
{
  "schemaVersion": 1,
  "scenarios": [
    {
      "id": "intro",
      "version": 1,
      "fragments": [
        "start",
        "meet_character",
        "finish"
      ]
    }
  ]
}
```

- `schemaVersion` is exactly `1`.
- `scenarios` is an array of scenario definitions.
- Each definition requires a non-empty `id`, a positive 32-bit integer
  `version`, and a non-empty `fragments` array.
- Fragment IDs are non-empty strings and unique within the definition.
- The pair `id` + `version` must be unique in the document and registry.
  Different versions of the same scenario may coexist.
- Unknown fields are rejected.

## Executable fragment factories

Configure the content source before starting the application. The registrar
receives a temporary registry containing the JSON definitions and binds the
corresponding C++ factories:

```cpp
application.configureScenarioContent(
    "data/scenarios.json",
    [](ScenarioRegistry& registry)
    {
        registry.registerFragmentFactory(
            "intro", 1, "start", &createIntroStartTask);
        registry.registerFragmentFactory(
            "intro", 1, "meet_character", &createMeetCharacterTask);
        registry.registerFragmentFactory(
            "intro", 1, "finish", &createIntroFinishTask);
    });

application.initialize();
```

During `initialize()`, the application reads the JSON file, registers metadata
in a staging registry, invokes the C++ factory registrar, and checks that every
declared fragment has a factory. It then analyzes all declared control-flow
graphs. Unknown graph references reject initialization; reachability, cycle, and
terminal warnings are retained and exposed by
`GameApplication::scenarioGraphDiagnostics()`. Only then is the staging registry
committed to the live application registry. Content loading happens before SDL
initialization and does not start any scenario automatically.

JSON declares which fragment IDs exist; it cannot provide or replace a factory.
This keeps executable behavior type-checked and under engine control. For
headless tests or setup, `initializeScenarioContent()` can run without creating
an SDL window. If no JSON source is configured, the existing manual registry
setup remains available for compatibility.

## Failure behavior

`ScenarioDefinitionJsonLoader::load` validates the complete document before
registration. Invalid JSON, unsupported schema versions, invalid definitions,
duplicate IDs, and conflicts with existing registry definitions are reported
separately. A failed batch does not partially modify the registry.


## Runtime reference validation

JSON metadata declares the allowed fragment IDs, while C++ fragment factories
produce typed instructions. Before an instruction changes persistent execution
state, the runner verifies every referenced continuation against the exact
scenario ID and version and confirms that the destination fragment has a
registered factory. This applies to `Continue`, all wait resume points, and
both the target and return point of `Call`. Invalid links produce
`ScenarioRunStatus::InvalidInstructionReference` and leave the current frame
unchanged. This check is performed when the instruction is produced; the engine
does not execute factories speculatively during content loading.


## Declarative control-flow graph

A scenario may optionally declare a `graph` object. It is analysis metadata;
C++ fragment factories remain the executable source of truth.

```json
{
  "id": "intro",
  "version": 1,
  "fragments": ["start", "meet_character", "finish", "optional_scene"],
  "graph": {
    "entries": ["start"],
    "transitions": [
      {"from": "start", "to": "meet_character"},
      {"from": "meet_character", "to": "finish"},
      {"from": "meet_character", "to": "optional_scene"}
    ],
    "terminals": ["finish", "optional_scene"]
  }
}
```

- `entries` is a required, non-empty array of entry fragment IDs.
- `transitions` is an optional array of `from` / `to` fragment pairs.
- `terminals` is an optional array of fragments declared to finish a flow
  (for example, fragments that yield `Complete` or `Return`).
- All arrays reject duplicate IDs/edges. Unknown graph references are reported
  by analysis rather than silently ignored.
- The whole `graph` object is optional for compatibility with existing content.

Run `ScenarioGraphAnalyzer::analyzeAll(registry)` after loading definitions to
receive diagnostics for every scenario version:

- Unknown entry, transition endpoint, or terminal: error.
- Unreachable fragment: warning.
- Cyclic strongly connected component (including self-loop): warning. Cycles
  are not rejected because loops may be intentional.
- No declared terminal reachable from an entry: warning.
- Missing graph metadata: warning indicating that static analysis is incomplete.

This is a declared graph, not automatic reverse engineering of coroutine code.
The analyzer cannot prove that a C++ factory emits only the declared transitions,
nor that a terminal declaration actually yields `Complete` or `Return`.
Runtime reference validation in `ScenarioRunner` remains authoritative for
actual instructions.


## Runtime trace comparison

Each `ScenarioRunner` result contains a typed trace. The execution coordinator
combines traces from all instances into `ScenarioExecutionResult::trace`.
`GameApplication` also retains a cumulative diagnostic trace, available through
`scenarioExecutionTrace()`; call `clearScenarioExecutionTrace()` to release it.
A successful save load clears this diagnostic history because execution resumes
from a different timeline.

Trace event kinds distinguish:

- `Continue` and wait instructions, including their continuation fragment;
- `Call` (callee scenario/version/fragment and caller return point);
- `Return` (callee and caller continuation);
- explicit `Complete` and coroutine completion.

Use `ScenarioTraceAnalyzer::compare(definition, trace)` to compare observed
same-version `Continue` and wait-continuation edges with the declared graph.
It reports runtime edges absent from JSON and declared edges not yet observed.
Calls, returns, waits and completions also have separate counters and are not
mistaken for ordinary transitions.

The comparison is based only on the supplied trace window. An unobserved
declared edge is not proof that the edge is unreachable; a finite playthrough
may simply not have selected the relevant branch. Likewise, the trace does not
prove that every possible runtime path has been exercised.


### External-signal requirements on transitions

A transition may optionally declare `"requiresSignal": true`:

```json
{"from": "decision", "to": "accepted", "requiresSignal": true}
```

This means the transition is gated by an external wait input (for example, a player choice or event) and automated test plans must provide at least one matching signal binding. The field defaults to `false`, so existing scenario JSON remains compatible. The loader accepts only a boolean value.

The declaration is metadata for test-plan analysis; runtime instructions and `ScenarioRunner` remain authoritative. The analyzer cannot infer the actual event ID, choice-set ID, or option ID, so those must be provided explicitly in `ScenarioTransitionSignal` bindings.


## First integrated Province scenario

The initial game content is stored in
`Game/Content/Scenarios/scenarios.json`. It declares `province_intro`
(version 1), with the flow:

`start -> decision -> after_choice -> accepted | declined`

The decision fragment waits on the `intro_choice` choice set. The two option
IDs are `accept` and `decline`; `after_choice` consumes the persisted
`ScenarioResumeInput` and chooses the matching continuation. Both branches
end explicitly with `CompleteInstruction`.

Executable factories are implemented in `Game/Scenarios/IntroScenario.cpp`.
`Game/main.cpp` registers those factories, registers the presentation choice
labels, and binds both choice alternatives as test signals before content
initialization. The scenario is started by the normal application entry point;
it currently pauses at the choice wait because a player-facing choice widget
has not yet been implemented.

## Headless scenario validation

The built executable can load the same production JSON and C++ factories
without initializing SDL:

```sh
./build/ProvinceEngine --validate-scenarios build/scenario-validation.json
```

The command exits nonzero if the scenario cannot load, the report cannot be
written, or any registered scenario does not pass validation. GitHub Actions
runs this command and uploads `scenario-validation.json` alongside CTest
reports. This makes the first checked-in game scenario part of CI rather than
validating only synthetic test fixtures.
