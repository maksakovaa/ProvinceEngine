#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>

using SaveSlotId = std::string;

struct SaveSlotInfo
{
    SaveSlotId id;
    std::uintmax_t fileSize = 0;
    std::filesystem::file_time_type lastModified{};
};
