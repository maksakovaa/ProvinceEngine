# Save document format migrations

The root `formatVersion` and individual section `schemaVersion` values describe different compatibility boundaries.

- Root migrations transform the complete JSON document before section validation and decoding.
- Section migrations remain owned by each `ISaveSectionSerializer` and transform only that section's payload.
- A root migration must not perform file I/O or mutate `GameState`.

## Registering root migrations

Register migrations on `SaveManager` before calling `finalizeRegistration()`:

```cpp
manager.registerFormatMigration(1,
    [](SaveValue& document, SaveError& error)
    {
        // Transform format version 1 into the shape expected by version 2.
        document["newRootField"] = "default";
        error = {};
        return true;
    });
```

Each registration describes exactly one step, from version N to N+1. The registry rejects duplicate source versions and invalid callbacks. During loading, it executes every required step in order.

A callback edits a temporary document. The registry advances `formatVersion` only after that callback succeeds. If a step is missing, throws, reports an error, or produces an invalid root value, the complete migration fails and its partial changes are discarded. The source document and live `GameState` remain unchanged.

New saves always use `SaveManager::FormatVersion`. The current root format is version 1; no historical root-format migration is enabled by default. This registry is the extension point for a future root-format change. Section-level migrations, such as the scenario section's version 1 to 2 conversion, continue to work independently.
