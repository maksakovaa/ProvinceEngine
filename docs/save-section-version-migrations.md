# Save section schema migrations

The root save format and each section payload have independent versions.
A section envelope stores `required`, `schemaVersion`, and `data`.
Changing one section's payload does not require changing the root `formatVersion`.

## Serializer contract

- `schemaVersion()` returns the version written by new saves.
- `supportsSchemaVersion(version)` declares versions that can be read.
- `deserializeVersioned(value, version, state, error)` reads the supplied version and migrates it into the current in-memory model.
- The default implementation supports only the current version and delegates to `deserialize()`.

`SaveManager` validates section versions before decoding, then passes the exact stored version to `deserializeVersioned()`. All sections are decoded into a temporary `GameState`; the live state is swapped only after every section and the global integrity validator succeed.

Saving after a successful migration always writes the current schema version because serialization uses `schemaVersion()`.

## Scenario section: version 1 to version 2

The scenario section is optional and currently writes schema version 2.

Version 1 stored a single text wait as:

```json
{
  "kind": "continue",
  "text": "A line of text",
  "resumePointId": "after_line"
}
```

Version 2 stores narration/dialogue sequences, including the current line index:

```json
{
  "kind": "text_sequence",
  "lines": [
    { "kind": "narration", "speaker": "", "text": "A line of text" }
  ],
  "currentLineIndex": 0,
  "resumePointId": "after_line"
}
```

When a version 1 save is loaded, the legacy text becomes one narration line at index zero. The continuation point and text are preserved. The next save writes the migrated state using schema version 2.

Older scenario payloads that predate wait-state persistence may omit `waitState` or `pendingResumeInput`; those fields retain their default empty state when loaded.
