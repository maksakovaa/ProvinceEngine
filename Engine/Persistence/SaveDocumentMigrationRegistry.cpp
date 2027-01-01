#include "SaveDocumentMigrationRegistry.h"

#include <nlohmann/json.hpp>

#include <exception>
#include <limits>
#include <string>
#include <utility>

namespace
{
SaveOperationResult migrationError(
    SaveErrorCode code,
    std::string path,
    std::string message)
{
    return SaveOperationResult({
        SaveError{code, {}, std::move(path), std::move(message)}
    });
}

bool readVersion(const SaveValue& document, std::uint32_t& version)
{
    if (!document.is_object())
        return false;
    const auto it = document.find("formatVersion");
    if (it == document.end() || !it->is_number_integer())
        return false;

    if (it->is_number_unsigned())
    {
        const auto value = it->get<std::uint64_t>();
        if (value > std::numeric_limits<std::uint32_t>::max())
            return false;
        version = static_cast<std::uint32_t>(value);
        return true;
    }

    const auto value = it->get<std::int64_t>();
    if (value < 0
        || static_cast<std::uint64_t>(value)
            > std::numeric_limits<std::uint32_t>::max())
        return false;
    version = static_cast<std::uint32_t>(value);
    return true;
}
}

SaveOperationResult SaveDocumentMigrationRegistry::registerMigration(
    std::uint32_t fromVersion,
    Migration migration)
{
    if (!migration || fromVersion == std::numeric_limits<std::uint32_t>::max())
        return migrationError(
            SaveErrorCode::InvalidArgument, "formatVersion",
            "A migration callback and a valid source version are required.");

    if (m_migrations.contains(fromVersion))
        return migrationError(
            SaveErrorCode::InvalidArgument, "formatVersion",
            "A migration from this format version is already registered.");

    m_migrations.emplace(fromVersion, std::move(migration));
    return {};
}

SaveOperationResult SaveDocumentMigrationRegistry::migrate(
    const SaveValue& document,
    std::uint32_t targetVersion,
    SaveValue& output) const
{
    std::uint32_t sourceVersion = 0;
    if (!readVersion(document, sourceVersion))
        return migrationError(
            SaveErrorCode::InvalidSaveStructure, "formatVersion",
            "Save document has an invalid format version.");

    if (sourceVersion > targetVersion)
        return migrationError(
            SaveErrorCode::UnsupportedFormatVersion, "formatVersion",
            "Save document format is newer than the supported version.");

    SaveValue candidate = document;
    while (sourceVersion < targetVersion)
    {
        const auto migration = m_migrations.find(sourceVersion);
        if (migration == m_migrations.end())
            return migrationError(
                SaveErrorCode::UnsupportedFormatVersion, "formatVersion",
                "No migration is registered for the required format-version step.");

        SaveError error;
        bool succeeded = false;
        try
        {
            succeeded = migration->second(candidate, error);
        }
        catch (const std::exception& exception)
        {
            error.message = exception.what();
        }
        catch (...)
        {
            error.message = "Migration callback threw an unknown exception.";
        }

        if (!succeeded || error.code != SaveErrorCode::None)
        {
            if (error.code == SaveErrorCode::None)
                error.code = SaveErrorCode::FormatMigrationFailed;
            if (error.path.empty())
                error.path = "formatVersion";
            if (error.message.empty())
                error.message = "Save document format migration failed.";
            return SaveOperationResult({std::move(error)});
        }

        if (!candidate.is_object())
            return migrationError(
                SaveErrorCode::FormatMigrationFailed, "formatVersion",
                "Migration produced a non-object save document.");

        ++sourceVersion;
        candidate["formatVersion"] = sourceVersion;
    }

    output.swap(candidate);
    return {};
}
