#pragma once

#include "SaveMetadata.h"

#include <cstdint>
#include <filesystem>
#include <string>

using SaveSlotId = std::string;

struct SaveSlotInfo
{
    SaveSlotId id;
    std::string title;
    std::string gameVersion;
    std::int64_t createdAt = 0;
    std::int64_t updatedAt = 0;
    std::uintmax_t fileSize = 0;

    // Kept as filesystem metadata for compatibility and diagnostics.
    std::filesystem::file_time_type lastModified{};
};
