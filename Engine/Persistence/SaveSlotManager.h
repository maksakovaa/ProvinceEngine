#pragma once

#include "SaveSlotListResult.h"
#include "SaveSystem.h"

#include <filesystem>
#include <string_view>

class SaveSlotManager final
{
public:
    SaveSlotManager(
        SaveSystem& saveSystem,
        std::filesystem::path saveDirectory);

    SaveOperationResult save(
        std::string_view slotId,
        const GameState& state);

    SaveOperationResult load(
        std::string_view slotId,
        GameState& state);

    bool exists(std::string_view slotId) const;
    SaveSlotListResult list() const;

    // Removing a missing slot is an error; no other slot is affected.
    SaveOperationResult remove(std::string_view slotId);

private:
    static bool isValidSlotId(std::string_view slotId) noexcept;
    std::filesystem::path pathFor(std::string_view slotId) const;

    SaveSystem& m_saveSystem;
    std::filesystem::path m_saveDirectory;
};
