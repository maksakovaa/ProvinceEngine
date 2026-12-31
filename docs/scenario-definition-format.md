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

After loading definitions, the application registers the implementation for
each fragment in C++:

```cpp
registry.registerFragmentFactory(
    "intro", 1, "start", &createIntroStartTask);
```

JSON declares which fragment IDs exist; it cannot provide or replace a factory.
This keeps executable behavior type-checked and under engine control. A scenario
may be loaded before all factories are registered, but the runner cannot execute
a fragment until its factory is available.

## Failure behavior

`ScenarioDefinitionJsonLoader::load` validates the complete document before
registration. Invalid JSON, unsupported schema versions, invalid definitions,
duplicate IDs, and conflicts with existing registry definitions are reported
separately. A failed batch does not partially modify the registry.
