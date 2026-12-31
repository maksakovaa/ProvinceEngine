#pragma once

#include "SaveDocumentCodec.h"
#include "SaveFileStorage.h"
#include "SaveManager.h"

#include <filesystem>

// Coordinates the complete save/load pipeline.
// The manager, codec and storage remain independently usable components.
class SaveSystem final
{
public:
    SaveSystem(
        SaveManager& manager,
        const SaveDocumentCodec& codec,
        const SaveFileStorage& storage) noexcept;

    // On failure, the target save file is preserved.
    SaveOperationResult save(
        const std::filesystem::path& path,
        const GameState& state);

    // On failure, the live GameState is unchanged.
    SaveOperationResult load(
        const std::filesystem::path& path,
        GameState& state);

private:
    SaveManager& m_manager;
    const SaveDocumentCodec& m_codec;
    const SaveFileStorage& m_storage;
};
