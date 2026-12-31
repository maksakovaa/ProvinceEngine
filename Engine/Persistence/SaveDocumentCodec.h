#pragma once

#include "SaveOperationResult.h"

#include <nlohmann/json_fwd.hpp>

#include <string>
#include <string_view>

using SaveValue = nlohmann::json;

// Converts an in-memory JSON value to and from its UTF-8 text representation.
// This class does not perform file I/O or interpret save-game structure.
class SaveDocumentCodec final
{
public:
    // Produces readable JSON with four-space indentation.
    // On failure, output remains unchanged.
    SaveOperationResult encode(
        const SaveValue& document,
        std::string& output) const;

    // Parses one complete JSON value.
    // On failure, output remains unchanged.
    SaveOperationResult decode(
        std::string_view input,
        SaveValue& output) const;
};
