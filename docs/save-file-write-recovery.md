# Save file write recovery

## Atomic replacement

SaveFileStorage writes a new document to a temporary file in the target directory. The temporary file is created exclusively: POSIX uses `O_CREAT | O_EXCL`, and Windows uses `CREATE_NEW`. A candidate that already exists is never opened with truncation; the writer tries another generated name. On POSIX, the file is initially created with owner read/write permissions.

Only after the complete write, flush, and close succeed does SaveFileStorage synchronize the temporary file and atomically replace the committed target. The parent directory is synchronized after replacement where supported. A failed write or failed replacement leaves the previous target untouched.

## Process interruption

If the process stops before the rename, the previous target remains the authoritative save and an incomplete temporary file may remain beside it. Loading always reads the exact target path; it does not scan for or promote temporary files. A later write uses a different candidate name and does not truncate or remove unknown temporary residue.

Exclusive creation also protects against a candidate-name collision between independent writers: only one writer can create a particular temporary path. A colliding writer retries with another generated name.

## Durability boundary

Linux synchronizes the temporary file with `fsync`, performs an atomic same-directory rename, and then synchronizes the parent directory with `fsync`. Windows uses `FlushFileBuffers` for the temporary file and `MoveFileExW` with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH` for replacement. Windows relies on the write-through replacement contract rather than a directory-handle flush, which is not consistently supported by Windows filesystems.

A failure before replacement leaves the old target untouched and reports `FileDurabilityFailed` or `FileWriteFailed`. A failure synchronizing the directory occurs after the rename: the new target is visible, but crash durability is uncertain, so the operation reports `FileDurabilityFailed`.

## Automated coverage

The SaveFileStorage test suite verifies that an orphaned temporary file cannot replace or obscure the committed target, and that a subsequent write succeeds without modifying that residue. Fault-injection tests cover file-sync, atomic-replacement, and directory-sync failures, including the distinction between failures before and after the replacement boundary. Thread-level concurrency tests cover independent slots and competing writes to one slot. Interprocess tests launch separate instances of the test executable behind a shared release gate, then verify that independent slots retain their own payloads and a shared slot contains one complete writer payload. Crash-recovery tests forcibly terminate a child process at the replacement boundary: before replacement, the old target remains readable and temporary residue is ignored; after replacement, the new complete target remains readable. SaveSlotManager also exposes an explicit damaged-slot backup operation. It first verifies that loading the slot fails, then copies the original bytes to `<slot>.sav.corrupt.bak` without overwrite semantics. The source remains untouched, readable slots are rejected, and an existing backup is never replaced. The backup uses a non-`.sav` suffix and therefore is not mistaken for a normal slot. SaveSlotManager fault-injection tests additionally verify that a failed slot save preserves both the previous game state and metadata, and a failed rename preserves the previous title and loadable game state. Process-crash tests exercise the full SaveSlotManager path: termination before replacement leaves the old slot document loadable, while termination after replacement leaves the new slot document loadable. Both cases verify that metadata remains readable and consistent with the committed document. Since slot metadata is stored in the same save document, data and metadata share one atomic replacement boundary. CI runs these tests alongside SaveSystem persistence tests.


## Damaged-save diagnostics

SaveSlotManager provides `diagnoseSlot`, which runs the normal load and validation pipeline against an isolated temporary `GameState`. A healthy slot returns success; a damaged slot returns the original structured `SaveError` entries, including error code, section ID where applicable, file path, and diagnostic message. Missing or invalid slot IDs are reported explicitly. Diagnosis does not mutate the live game state or rewrite the save file. Tests verify malformed JSON diagnostics, healthy and missing slots, and byte-for-byte preservation of the damaged source.


## Explicit restoration from a validated backup

SaveSlotManager provides `restoreSlotFromBackup(slotId, backupPath, confirmReplaceDamagedSlot)`. The source is an explicitly supplied save file and must pass the complete normal load/validation pipeline before the destination is touched. The method copies the exact validated document bytes through SaveFileStorage's atomic replacement path, preserving metadata, legacy representation, and unknown optional sections. The `.corrupt.bak` file created by `backupDamagedSlot` is a byte-for-byte copy of the damaged original; it is a preservation artifact, not necessarily a valid recovery source.

A missing destination slot can be restored without replacement confirmation. An existing destination must be a regular file, must fail normal loading, and requires explicit confirmation. A healthy destination is never replaced. Before replacing a damaged destination, its exact bytes are copied to `<slot>.sav.pre-restore.bak` using no-overwrite semantics. If that preservation file already exists, restoration stops without changing either file. Invalid backups are rejected before preservation or destination changes. If atomic replacement fails, the damaged destination remains in place and the pre-restoration copy remains available. Tests cover confirmation, invalid backups, healthy destinations, missing destinations, pre-existing preservation copies, and injected replacement failure.


## Interrupted explicit restoration

Before replacing a damaged destination, SaveSlotManager copies its bytes to `.pre-restore.bak` with no-overwrite semantics. The copy operation must complete successfully before the restore write can begin. If the process stops at the subsequent replacement boundary, the original remains in place and the completed `.pre-restore.bak` remains available. A later explicit retry compares the existing preservation file byte-for-byte with the still-damaged destination: an identical copy is accepted as the result of the interrupted prior attempt, while a different or non-regular file blocks recovery and is never overwritten. If the process stops after the slot replacement, the slot contains the complete validated backup and the pre-restoration copy remains intact; a repeated attempt is rejected because the destination is now healthy. Process-termination tests exercise both sides of the restoration replacement boundary and verify retry behavior and backup preservation.


## Interrupted preservation-copy creation

The pre-restoration copy is now written through SaveFileStorage's temporary-file, synchronization, and atomic-publication path rather than copied directly into its final name. If the process stops while the temporary copy is being written or synchronized, the damaged slot remains unchanged and no partial `.pre-restore.bak` is published. The orphaned temporary file is ignored by slot discovery and later writes use a distinct temporary name. A subsequent restore attempt can create the preservation copy and continue. A process-termination test stops the child while the temporary preservation file is awaiting synchronization, then verifies the original bytes, unpublished temporary residue, successful retry, and final restored state.

## Restore failure-injection coverage

SaveSlotManager restoration tests inject failures at each durability boundary of the destination write. A temporary restored file-sync failure and an atomic replacement failure must leave the damaged destination byte-for-byte unchanged while retaining the exact `.pre-restore.bak`. A parent-directory synchronization failure occurs after atomic replacement: the operation reports uncertain durability, but the complete restored document is visible and loadable, the preservation copy remains unchanged, and a retry is rejected because the destination is already healthy. These cases distinguish pre-replacement failures from post-replacement durability failures.

## Preservation-copy failure injection

The restore tests also inject failures while publishing the `.pre-restore.bak` itself. A temporary-file sync failure or atomic replacement failure must leave the damaged destination unchanged and must not publish a final preservation copy; a subsequent retry must succeed. A directory-sync failure happens after the preservation copy is visible: restoration stops before replacing the damaged slot, keeps the exact byte-for-byte copy, and permits retry only when that existing copy matches the damaged source.

## Per-slot mutation locks

SaveSlotManager serializes operations that can change a slot or its recovery artifacts: create, save, rename, remove, damaged-slot backup, and explicit restore. Each operation acquires an exclusive OS-level lock associated with the slot before inspecting or changing its files. Linux uses flock on a no-follow regular lock file; Windows uses LockFileEx on a handle opened without following reparse points. The lock file is deliberately persistent: deleting it after unlock could let concurrent processes lock different file objects under the same name. Lock files use a non-.sav suffix and are ignored by normal slot discovery. Process termination releases the OS lock automatically.

A process-level regression test pauses one restore after it has acquired the slot lock, starts a second restore for the same slot, verifies that the second process remains blocked, then releases the first. The first restore commits the validated save; the second then observes a healthy destination and refuses to replace it. The final slot remains complete and loadable.
