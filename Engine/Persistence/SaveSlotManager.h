#pragma once

#include "SaveMetadata.h"
#include "SaveSlotListResult.h"
#include "SaveSlotSortOrder.h"
#include "SaveSystem.h"

#include <filesystem>
#include <string>
#include <string_view>

class SaveSlotManager final
{
public:
    SaveSlotManager(
        SaveSystem& saveSystem,
        std::filesystem::path saveDirectory,
        std::string gameVersion);

    // Creates a new slot. Fails if a slot with this ID already exists.
    SaveOperationResult create(
        std::string_view slotId,
        std::string_view title,
        const GameState& state);

    // Creates a default-titled slot if absent, otherwise overwrites it.
    SaveOperationResult save(
        std::string_view slotId,
        const GameState& state);

    SaveOperationResult load(
        std::string_view slotId,
        GameState& state);

    SaveOperationResult readMetadata(
        std::string_view slotId,
        SaveMetadata& metadata) const;

    SaveOperationResult rename(
        std::string_view slotId,
        std::string_view newTitle);

    SaveOperationResult getInfo(
        std::string_view slotId,
        SaveSlotInfo& info) const;

    bool exists(std::string_view slotId) const;

    SaveSlotListResult list(
        SaveSlotSortOrder order = SaveSlotSortOrder::NewestFirst) const;

    SaveOperationResult remove(std::string_view slotId);

    // Preserves an unreadable slot byte-for-byte as '<slot>.sav.corrupt.bak'.
    // Existing backups are never overwritten; the original slot is never modified.
    // Validates a slot without changing live state or the save file. On failure,
    // returns the structured SaveError diagnostics produced by the persistence pipeline.
    SaveOperationResult diagnoseSlot(std::string_view slotId) const;

    SaveOperationResult backupDamagedSlot(std::string_view slotId) const;

    // Restores a validated external backup. Replacing an existing damaged slot
    // requires explicit confirmation; its exact bytes are preserved as
    // '<slot>.sav.pre-restore.bak', which is never overwritten.
    SaveOperationResult restoreSlotFromBackup(
        std::string_view slotId,
        const std::filesystem::path& backupPath,
        bool confirmReplaceDamagedSlot = false);

private:
    static bool isValidSlotId(std::string_view slotId) noexcept;
    static bool isValidTitle(std::string_view title) noexcept;

    std::filesystem::path pathFor(std::string_view slotId) const;
    SaveMetadata legacyMetadata(
        std::string_view slotId,
        const std::filesystem::path& path) const;

    SaveOperationResult createWithMetadata(
        std::string_view slotId,
        std::string_view title,
        const GameState& state);

    bool inspectSlot(
        std::string_view slotId,
        SaveSlotInfo& info) const;

    SaveSystem& m_saveSystem;
    std::filesystem::path m_saveDirectory;
    std::string m_gameVersion;
};
