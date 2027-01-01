#pragma once

#include "SaveOperationResult.h"

#include <filesystem>
#include <string>
#include <string_view>

// Reads and writes opaque save-file contents.
// This class does not interpret JSON or game-state data.
class SaveFileStorage final
{
public:
    // Reads the complete file in binary mode.
    // On failure, output remains unchanged.
    SaveOperationResult read(
        const std::filesystem::path& path,
        std::string& output) const;

    // Writes through a temporary file, synchronizes its contents, atomically
    // replaces the target, then synchronizes the parent directory where supported.
    // A directory-sync failure is reported after replacement; durability is uncertain.
    SaveOperationResult write(
        const std::filesystem::path& path,
        std::string_view contents) const;
};
