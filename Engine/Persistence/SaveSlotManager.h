#pragma once

#include "SaveMetadata.h"
#include "SaveSlotListResult.h"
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

    bool exists(std::string_view slotId) const;
    SaveSlotListResult list() const;

    SaveOperationResult remove(std::string_view slotId);

private:
    static bool isValidSlotId(std::string_view slotId) noexcept;
    std::filesystem::path pathFor(std::string_view slotId) const;
    SaveMetadata legacyMetadata(
        std::string_view slotId,
        const std::filesystem::path& path) const;

    SaveSystem& m_saveSystem;
    std::filesystem::path m_saveDirectory;
    std::string m_gameVersion;
};
