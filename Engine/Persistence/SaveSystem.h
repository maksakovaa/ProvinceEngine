#pragma once

#include "SaveDocumentCodec.h"
#include "SaveFileStorage.h"
#include "SaveManager.h"
#include "SaveMetadata.h"

#include <filesystem>

class SaveSystem final
{
public:
    SaveSystem(
        SaveManager& manager,
        const SaveDocumentCodec& codec,
        const SaveFileStorage& storage) noexcept;

    // Legacy overload: writes the game document without slot metadata.
    SaveOperationResult save(
        const std::filesystem::path& path,
        const GameState& state);

    // Writes game state and root-document metadata in one atomic file write.
    SaveOperationResult save(
        const std::filesystem::path& path,
        const GameState& state,
        const SaveMetadata& metadata);

    // On failure, the live GameState and metadata output are unchanged.
    SaveOperationResult load(
        const std::filesystem::path& path,
        GameState& state);

    SaveOperationResult load(
        const std::filesystem::path& path,
        GameState& state,
        SaveMetadata* metadata);

    // found is false for a legacy save without metadata.
    // On failure, metadata and found remain unchanged.
    SaveOperationResult readMetadata(
        const std::filesystem::path& path,
        SaveMetadata& metadata,
        bool& found) const;

    // Validates a source save and copies its exact document bytes to the destination
    // using the normal atomic, durable storage path. The destination may be replaced.
    SaveOperationResult restoreFromFile(
        const std::filesystem::path& source,
        const std::filesystem::path& destination);

    // Copies arbitrary source bytes to a destination through the atomic storage path.
    // Used to preserve damaged documents without parsing or rewriting them.
    SaveOperationResult copyFileAtomically(
        const std::filesystem::path& source,
        const std::filesystem::path& destination);

    // Rewrites only the root metadata while preserving all game sections.
    SaveOperationResult writeMetadata(
        const std::filesystem::path& path,
        const SaveMetadata& metadata);

private:
    SaveManager& m_manager;
    const SaveDocumentCodec& m_codec;
    const SaveFileStorage& m_storage;
};
