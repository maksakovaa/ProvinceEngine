#pragma once

#include "ScenarioRegistry.h"

#include <cstddef>
#include <string>
#include <string_view>

enum class ScenarioDefinitionJsonLoadStatus
{
    Loaded,
    InvalidJson,
    InvalidDocument,
    RegistrationConflict
};

struct ScenarioDefinitionJsonLoadResult
{
    ScenarioDefinitionJsonLoadStatus status =
        ScenarioDefinitionJsonLoadStatus::InvalidDocument;
    std::size_t loadedCount = 0;
    std::string errorPath;
    std::string message;

    bool succeeded() const noexcept
    {
        return status == ScenarioDefinitionJsonLoadStatus::Loaded;
    }
};

// Loads scenario metadata only. Executable fragment factories remain C++
// registrations and are deliberately not deserialized from JSON.
class ScenarioDefinitionJsonLoader final
{
public:
    ScenarioDefinitionJsonLoadResult load(
        std::string_view document,
        ScenarioRegistry& registry) const;
};
