#pragma once

#include <string>

enum class SaveErrorCode
{
    None,
    InvalidArgument,
    FileReadFailed,
    FileWriteFailed,
    JsonParseFailed,
    JsonEncodeFailed,
    InvalidSaveStructure,
    UnsupportedFormatVersion,
    MissingRequiredSection,
    UnknownRequiredSection,
    DuplicateSectionSerializer,
    MissingSectionSerializer,
    UnsupportedSectionVersion,
    SectionSerializationFailed,
    SectionDeserializationFailed,
    IntegrityValidationFailed,
    SaveSlotNotFound,
    UnsupportedMetadataVersion,
    FormatMigrationFailed,
    FileDurabilityFailed
};

// Diagnostic information for one persistence failure.
// sectionId and path may be empty when an error is not section-specific.
// message is intended for logs and diagnostics, not programmatic branching.
struct SaveError
{
    SaveErrorCode code = SaveErrorCode::None;
    std::string sectionId;
    std::string path;
    std::string message;
};
