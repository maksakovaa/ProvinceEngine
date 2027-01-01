#pragma once

#include "SaveOperationResult.h"

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

struct SaveFileStorageHooks
{
    std::function<SaveOperationResult(const std::filesystem::path&)> syncFile;
    std::function<SaveOperationResult(
        const std::filesystem::path&, const std::filesystem::path&)> replaceFile;
    std::function<SaveOperationResult(const std::filesystem::path&)> syncDirectory;
};

// Reads and writes opaque save-file contents.
// This class does not interpret JSON or game-state data.
class SaveFileStorage final
{
public:
    explicit SaveFileStorage(SaveFileStorageHooks hooks = {});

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

private:
    SaveFileStorageHooks m_hooks;
};
