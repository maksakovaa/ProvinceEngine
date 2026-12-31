#pragma once

#include "ChoiceRegistry.h"

#include <cstddef>
#include <string>
#include <string_view>

enum class ChoiceSetJsonLoadStatus
{
    Loaded,
    InvalidJson,
    InvalidDocument,
    RegistrationConflict
};

struct ChoiceSetJsonLoadResult
{
    ChoiceSetJsonLoadStatus status = ChoiceSetJsonLoadStatus::InvalidDocument;
    std::size_t loadedCount = 0;
    std::string errorPath;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == ChoiceSetJsonLoadStatus::Loaded;
    }
};

// Loads a versioned choice-content document and registers all its sets
// atomically. The loader owns neither the registry nor the source document.
class ChoiceSetJsonLoader final
{
public:
    ChoiceSetJsonLoadResult load(
        std::string_view document,
        ChoiceRegistry& registry) const;
};
