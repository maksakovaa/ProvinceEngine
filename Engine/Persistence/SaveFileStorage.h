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

    // Writes through a temporary file in the target directory, then renames it
    // over the target. On failure, the previous target file is preserved.
    SaveOperationResult write(
        const std::filesystem::path& path,
        std::string_view contents) const;
};
