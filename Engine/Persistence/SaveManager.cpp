#include "SaveManager.h"

#include <cstdint>
#include <exception>

#include <limits>
#include <string>
#include <utility>

namespace
{
SaveOperationResult failure(
    SaveErrorCode code,
    std::string sectionId = {},
    std::string path = {},
    std::string message = {})
{
    return SaveOperationResult({
        SaveError{code, std::move(sectionId), std::move(path), std::move(message)}
    });
}

std::string integrityMessage(GameStateIntegrityIssueType type)
{
    switch (type)
    {
    case GameStateIntegrityIssueType::InvalidDayNumber:
        return "Invalid day number";
    case GameStateIntegrityIssueType::InvalidMinuteOfDay:
        return "Invalid minute of day";
    case GameStateIntegrityIssueType::CharacterStateInvalid:
        return "Character state integrity violation";
    case GameStateIntegrityIssueType::ActiveCharacterNotFound:
        return "Active character does not exist";
    }
    return "Unknown integrity violation";
}
}

SaveOperationResult SaveManager::registerSerializer(
    std::unique_ptr<ISaveSectionSerializer> serializer)
{
    if (m_registrationFinalized)
    {
        return failure(
            SaveErrorCode::InvalidArgument, {}, {},
            "Serializer registration has already been finalized");
    }

    if (!serializer)
    {
        return failure(
            SaveErrorCode::InvalidArgument, {}, {},
            "Serializer pointer must not be null");
    }

    const std::string id(serializer->sectionId());
    if (id.empty() || serializer->schemaVersion() == 0)
    {
        return failure(
            SaveErrorCode::InvalidArgument, id, {},
            "Serializer must have a non-empty section ID and a schema version >= 1");
    }

    if (m_serializersById.contains(id))
    {
        return failure(
            SaveErrorCode::DuplicateSectionSerializer, id, {},
            "A serializer for this section is already registered");
    }

    ISaveSectionSerializer* raw = serializer.get();
    m_serializers.push_back(std::move(serializer));
    m_serializersById.emplace(id, raw);
    return {};
}

SaveOperationResult SaveManager::registerFormatMigration(
    std::uint32_t fromVersion,
    SaveDocumentMigrationRegistry::Migration migration)
{
    if (m_registrationFinalized)
    {
        return failure(
            SaveErrorCode::InvalidArgument, {}, "formatVersion",
            "Persistence registration has already been finalized");
    }
    return m_formatMigrations.registerMigration(fromVersion, std::move(migration));
}

SaveOperationResult SaveManager::finalizeRegistration()
{
    if (m_registrationFinalized)
    {
        return failure(
            SaveErrorCode::InvalidArgument, {}, {},
            "Serializer registration has already been finalized");
    }

    m_registrationFinalized = true;
    return {};
}

SaveOperationResult SaveManager::serialize(
    const GameState& state,
    SaveValue& output) const
{
    const auto integrityIssues = m_integrityValidator.validate(state);
    if (!integrityIssues.empty())
    {
        std::vector<SaveError> errors;
        errors.reserve(integrityIssues.size());
        for (const auto& issue : integrityIssues)
        {
            errors.push_back({
                SaveErrorCode::IntegrityValidationFailed,
                {},
                issue.path,
                integrityMessage(issue.type)
            });
        }
        return SaveOperationResult(std::move(errors));
    }

    SaveValue sections = SaveValue::object();

    for (const auto& [id, value] : m_unknownOptionalSections)
    {
        if (!m_serializersById.contains(id))
            sections[id] = value;
    }

    for (const auto& serializer : m_serializers)
    {
        SaveValue data;
        SaveError error;
        if (!serializer->serialize(state, data, error))
        {
            if (error.code == SaveErrorCode::None)
                error.code = SaveErrorCode::SectionSerializationFailed;
            if (error.sectionId.empty())
                error.sectionId = std::string(serializer->sectionId());
            return SaveOperationResult({std::move(error)});
        }

        // A successful serializer must leave the diagnostic clear.
        if (error.code != SaveErrorCode::None)
        {
            return failure(
                SaveErrorCode::SectionSerializationFailed,
                std::string(serializer->sectionId()), {},
                "Serializer returned success with a non-empty error");
        }

        SaveValue section = SaveValue::object();
        section["required"] = serializer->required();
        section["schemaVersion"] = serializer->schemaVersion();
        section["data"] = std::move(data);
        sections[std::string(serializer->sectionId())] = std::move(section);
    }

    SaveValue document = SaveValue::object();
    document["formatVersion"] = FormatVersion;
    document["sections"] = std::move(sections);
    output = std::move(document);
    return {};
}

SaveOperationResult SaveManager::deserialize(
    const SaveValue& document,
    GameState& state)
{
    if (!document.is_object()
        || !document.contains("formatVersion")
        || !(document.at("formatVersion").is_number_integer()
             || document.at("formatVersion").is_number_unsigned()))
    {
        return failure(
            SaveErrorCode::InvalidSaveStructure, {}, "formatVersion",
            "Save root must contain an integer formatVersion");
    }

    std::uint64_t sourceVersion = 0;
    try
    {
        if (document.at("formatVersion").is_number_unsigned())
            sourceVersion = document.at("formatVersion").get<std::uint64_t>();
        else
        {
            const auto signedVersion =
                document.at("formatVersion").get<std::int64_t>();
            if (signedVersion < 0)
                return failure(
                    SaveErrorCode::InvalidSaveStructure, {}, "formatVersion",
                    "Save format version must not be negative");
            sourceVersion = static_cast<std::uint64_t>(signedVersion);
        }
    }
    catch (const std::exception&)
    {
        return failure(
            SaveErrorCode::InvalidSaveStructure, {}, "formatVersion",
            "Save format version is outside the supported integer range");
    }

    if (sourceVersion > FormatVersion)
    {
        return failure(
            SaveErrorCode::UnsupportedFormatVersion, {}, "formatVersion",
            "Save document format is newer than the supported version");
    }

    SaveValue migratedDocument;
    const SaveValue* activeDocument = &document;
    if (sourceVersion < FormatVersion)
    {
        auto migrationResult = m_formatMigrations.migrate(
            document, FormatVersion, migratedDocument);
        if (!migrationResult.succeeded())
            return migrationResult;
        activeDocument = &migratedDocument;
    }

    if (!activeDocument->contains("sections")
        || !activeDocument->at("sections").is_object())
    {
        return failure(
            SaveErrorCode::InvalidSaveStructure, {}, "sections",
            "Save root must contain an object sections");
    }

    const SaveValue& sections = activeDocument->at("sections");
    for (auto it = sections.begin(); it != sections.end(); ++it)
    {
        if (!it.value().is_object()
            || !it.value().contains("required")
            || !it.value().at("required").is_boolean()
            || !it.value().contains("schemaVersion")
            || !(it.value().at("schemaVersion").is_number_integer()
                  || it.value().at("schemaVersion").is_number_unsigned())
            || !it.value().contains("data"))
        {
            return failure(
                SaveErrorCode::InvalidSaveStructure, it.key(),
                "sections." + it.key(),
                "Section envelope must contain required, schemaVersion and data");
        }

        const bool required = it.value().at("required").get<bool>();
        if (!m_serializersById.contains(it.key()) && required)
        {
            return failure(
                SaveErrorCode::UnknownRequiredSection, it.key(),
                "sections." + it.key(),
                "Save contains an unknown required section");
        }
    }

    for (const auto& serializer : m_serializers)
    {
        const std::string id(serializer->sectionId());
        const auto it = sections.find(id);
        if (it == sections.end() && serializer->required())
        {
            return failure(
                SaveErrorCode::MissingRequiredSection, id,
                "sections." + id,
                "A required section is missing");
        }
        if (it != sections.end())
        {
            const auto version = it->at("schemaVersion").get<std::uint64_t>();
            if (version > std::numeric_limits<std::uint32_t>::max()
                || !serializer->supportsSchemaVersion(static_cast<std::uint32_t>(version)))
            {
                return failure(
                    SaveErrorCode::UnsupportedSectionVersion, id,
                    "sections." + id + ".schemaVersion",
                    "Unsupported section schema version");
            }
        }
    }

    // Missing optional sections remain at their default-constructed values.
    // The live state is not touched until every section and invariant passes.
    GameState candidate;

    for (const auto& serializer : m_serializers)
    {
        const std::string id(serializer->sectionId());
        const auto it = sections.find(id);
        if (it == sections.end())
            continue;

        SaveError error;
        const auto version = static_cast<std::uint32_t>(
            it->at("schemaVersion").get<std::uint64_t>());
        if (!serializer->deserializeVersioned(
                it->at("data"), version, candidate, error))
        {
            if (error.code == SaveErrorCode::None)
                error.code = SaveErrorCode::SectionDeserializationFailed;
            if (error.sectionId.empty())
                error.sectionId = id;
            return SaveOperationResult({std::move(error)});
        }

        if (error.code != SaveErrorCode::None)
        {
            return failure(
                SaveErrorCode::SectionDeserializationFailed, id, {},
                "Serializer returned success with a non-empty error");
        }
    }

    const auto integrityIssues = m_integrityValidator.validate(candidate);
    if (!integrityIssues.empty())
    {
        std::vector<SaveError> errors;
        errors.reserve(integrityIssues.size());
        for (const auto& issue : integrityIssues)
        {
            errors.push_back({
                SaveErrorCode::IntegrityValidationFailed,
                {},
                issue.path,
                integrityMessage(issue.type)
            });
        }
        return SaveOperationResult(std::move(errors));
    }

    std::map<std::string, SaveValue> unknownOptional;
    for (auto it = sections.begin(); it != sections.end(); ++it)
    {
        if (!m_serializersById.contains(it.key()))
            unknownOptional.emplace(it.key(), it.value());
    }

    swap(state, candidate);
    m_unknownOptionalSections.swap(unknownOptional);
    return {};
}
