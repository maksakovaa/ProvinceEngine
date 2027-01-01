# Save file write recovery

## Atomic replacement

SaveFileStorage writes a new document to a temporary file in the target directory. Only after the complete write, flush, and close succeed does it rename the temporary file over the committed save. A failed write or failed rename leaves the previous target untouched; temporary files created by a failed operation are removed when the process is still running and can execute cleanup.

## Process interruption

If the process stops before the rename, the previous target remains the authoritative save and an incomplete temporary file may remain beside it. Loading always reads the exact target path; it does not scan for or promote temporary files. A later write uses a different temporary name and can replace the target normally. Unknown temporary residue is intentionally left untouched rather than risking deletion of another active writer's file.

## Durability boundary

The current implementation provides same-filesystem atomic replacement semantics, but it does not call platform-specific file or directory synchronization primitives (such as fsync). Therefore it protects against ordinary process interruption before replacement, but does not claim power-loss durability after a successful return. Stronger crash durability would require an explicit platform layer that synchronizes the temporary file before rename and the parent directory after rename.

## Automated coverage

The SaveFileStorage test suite verifies that an orphaned temporary file cannot replace or obscure the committed target, and that a subsequent write succeeds without modifying that residue. CI runs this test alongside SaveSystem and SaveSlotManager persistence tests.


## Crash durability

Before replacement, `SaveFileStorage` flushes and closes the stream, then synchronizes the temporary file to stable storage. Linux uses `fsync` on the temporary file, performs an atomic same-directory rename, and then `fsync` on the parent directory. Windows uses `FlushFileBuffers` for the temporary file and `MoveFileExW` with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH` for replacement.

A failure before replacement leaves the old target untouched and reports `FileDurabilityFailed` or `FileWriteFailed`. A failure synchronizing the directory occurs after the rename: the new target is visible, but crash durability is uncertain, so the operation reports `FileDurabilityFailed`. Windows relies on the write-through replacement contract rather than a directory-handle flush, which is not consistently supported by Windows filesystems.


## Fault-injection tests

`SaveFileStorageHooks` allows the storage test suite to inject failures at the file-sync, atomic-replacement, and directory-sync stages without depending on filesystem permissions or platform-specific failure tricks.

The tests assert the distinct outcomes:
- File-sync failure: the old committed save remains intact and the temporary file is removed.
- Replacement failure: the old committed save remains intact and the temporary file is removed.
- Directory-sync failure: the new file is already visible; the operation reports uncertain durability rather than claiming rollback.
