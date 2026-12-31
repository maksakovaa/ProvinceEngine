#pragma once

#include <cstdint>
#include <string>

// Metadata belongs to the save document, not to the persistent GameState.
struct SaveMetadata
{
    static constexpr int CurrentVersion = 1;

    int metadataVersion = CurrentVersion;
    std::string title;
    std::string gameVersion;
    std::int64_t createdAt = 0;
    std::int64_t updatedAt = 0;
};
