#pragma once

#include <string>

enum class SaveErrorCode
{
    InvalidArgument,
    FileReadFailed,
    FileWriteFailed,
    JsonParseFailed,
    InvalidSaveStructure,
    UnsupportedFormatVersion,
    MissingRequiredSection,
    UnknownRequiredSection,
    DuplicateSectionSerializer,
    MissingSectionSerializer,
    UnsupportedSectionVersion,
    SectionSerializationFailed,
    SectionDeserializationFailed,
    IntegrityValidationFailed
};

// Diagnostic information for one persistence failure.
// sectionId and path may be empty when an error is not section-specific.
// message is intended for logs and diagnostics, not programmatic branching.
struct SaveError
{
    SaveErrorCode code = SaveErrorCode::InvalidArgument;
    std::string sectionId;
    std::string path;
    std::string message;
};
