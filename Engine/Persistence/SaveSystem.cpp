#include "SaveSystem.h"

#include <nlohmann/json.hpp>

#include <limits>
#include <string>
#include <utility>

namespace
{
SaveOperationResult withDocumentPath(
    const SaveOperationResult& result,
    const std::filesystem::path& path)
{
    if (result.succeeded())
        return result;

    auto errors = result.errors();
    for (auto& error : errors)
    {
        if (error.path.empty())
            error.path = path.string();
    }
    return SaveOperationResult(std::move(errors));
}

SaveOperationResult metadataError(
    SaveErrorCode code,
    const std::filesystem::path& path,
    std::string message)
{
    return SaveOperationResult({
        SaveError{code, {}, path.string(), std::move(message)}
    });
}

bool readInt64(const SaveValue& value, std::int64_t& output)
{
    if (!value.is_number_integer())
        return false;

    if (value.is_number_unsigned())
    {
        const auto number = value.get<std::uint64_t>();
        if (number > static_cast<std::uint64_t>(
                std::numeric_limits<std::int64_t>::max()))
            return false;
        output = static_cast<std::int64_t>(number);
        return true;
    }

    output = value.get<std::int64_t>();
    return true;
}

SaveOperationResult decodeMetadata(
    const SaveValue& document,
    const std::filesystem::path& path,
    SaveMetadata& output,
    bool& found)
{
    if (!document.is_object())
        return metadataError(SaveErrorCode::InvalidSaveStructure, path,
                             "Save document root must be an object.");

    const auto it = document.find("metadata");
    if (it == document.end())
    {
        found = false;
        return {};
    }

    const SaveValue& value = *it;
    if (!value.is_object())
        return metadataError(SaveErrorCode::InvalidSaveStructure, path,
                             "Save metadata must be an object.");

    const auto version = value.find("metadataVersion");
    const auto title = value.find("title");
    const auto gameVersion = value.find("gameVersion");
    const auto createdAt = value.find("createdAt");
    const auto updatedAt = value.find("updatedAt");

    if (version == value.end() || !version->is_number_integer()
        || title == value.end() || !title->is_string()
        || gameVersion == value.end() || !gameVersion->is_string()
        || createdAt == value.end() || updatedAt == value.end())
    {
        return metadataError(SaveErrorCode::InvalidSaveStructure, path,
                             "Save metadata is missing required fields or has invalid types.");
    }

    std::int64_t metadataVersionValue = 0;
    if (!readInt64(*version, metadataVersionValue)
        || metadataVersionValue != SaveMetadata::CurrentVersion)
        return metadataError(SaveErrorCode::UnsupportedMetadataVersion, path,
                             "Unsupported save metadata version.");

    const int metadataVersion = static_cast<int>(metadataVersionValue);

    SaveMetadata parsed;
    parsed.metadataVersion = metadataVersion;
    parsed.title = title->get<std::string>();
    parsed.gameVersion = gameVersion->get<std::string>();
    if (parsed.title.empty())
        return metadataError(SaveErrorCode::InvalidSaveStructure, path,
                             "Save metadata title must not be empty.");

    if (!readInt64(*createdAt, parsed.createdAt)
        || !readInt64(*updatedAt, parsed.updatedAt)
        || parsed.createdAt < 0 || parsed.updatedAt < parsed.createdAt)
    {
        return metadataError(SaveErrorCode::InvalidSaveStructure, path,
                             "Save metadata timestamps must be non-negative and updatedAt must not precede createdAt.");
    }

    output = std::move(parsed);
    found = true;
    return {};
}

SaveValue encodeMetadata(const SaveMetadata& metadata)
{
    return SaveValue{
        {"metadataVersion", metadata.metadataVersion},
        {"title", metadata.title},
        {"gameVersion", metadata.gameVersion},
        {"createdAt", metadata.createdAt},
        {"updatedAt", metadata.updatedAt}
    };
}

bool isValidMetadata(const SaveMetadata& metadata)
{
    return metadata.metadataVersion == SaveMetadata::CurrentVersion
        && !metadata.title.empty()
        && metadata.createdAt >= 0
        && metadata.updatedAt >= metadata.createdAt;
}
}

SaveSystem::SaveSystem(
    SaveManager& manager,
    const SaveDocumentCodec& codec,
    const SaveFileStorage& storage) noexcept
    : m_manager(manager)
    , m_codec(codec)
    , m_storage(storage)
{
}

SaveOperationResult SaveSystem::save(
    const std::filesystem::path& path,
    const GameState& state)
{
    SaveValue document;
    auto result = m_manager.serialize(state, document);
    if (!result.succeeded())
        return result;

    std::string contents;
    result = m_codec.encode(document, contents);
    if (!result.succeeded())
        return result;

    return m_storage.write(path, contents);
}

SaveOperationResult SaveSystem::save(
    const std::filesystem::path& path,
    const GameState& state,
    const SaveMetadata& metadata)
{
    if (!isValidMetadata(metadata))
        return metadataError(SaveErrorCode::InvalidArgument, path,
                             "Save metadata is invalid.");

    SaveValue document;
    auto result = m_manager.serialize(state, document);
    if (!result.succeeded())
        return result;

    document["metadata"] = encodeMetadata(metadata);

    std::string contents;
    result = m_codec.encode(document, contents);
    if (!result.succeeded())
        return result;

    return m_storage.write(path, contents);
}

SaveOperationResult SaveSystem::load(
    const std::filesystem::path& path,
    GameState& state)
{
    return load(path, state, nullptr);
}

SaveOperationResult SaveSystem::load(
    const std::filesystem::path& path,
    GameState& state,
    SaveMetadata* metadata)
{
    std::string contents;
    auto result = m_storage.read(path, contents);
    if (!result.succeeded())
        return result;

    SaveValue document;
    result = m_codec.decode(contents, document);
    if (!result.succeeded())
        return withDocumentPath(result, path);

    SaveMetadata parsedMetadata;
    bool metadataFound = false;
    result = decodeMetadata(document, path, parsedMetadata, metadataFound);
    if (!result.succeeded())
        return result;

    result = m_manager.deserialize(document, state);
    if (!result.succeeded())
        return withDocumentPath(result, path);

    if (metadata != nullptr)
        *metadata = metadataFound ? std::move(parsedMetadata) : SaveMetadata{};

    return {};
}

SaveOperationResult SaveSystem::readMetadata(
    const std::filesystem::path& path,
    SaveMetadata& metadata,
    bool& found) const
{
    std::string contents;
    auto result = m_storage.read(path, contents);
    if (!result.succeeded())
        return result;

    SaveValue document;
    result = m_codec.decode(contents, document);
    if (!result.succeeded())
        return result;

    SaveMetadata parsed;
    bool parsedFound = false;
    result = decodeMetadata(document, path, parsed, parsedFound);
    if (!result.succeeded())
        return result;

    if (parsedFound)
        metadata = std::move(parsed);
    found = parsedFound;
    return {};
}

SaveOperationResult SaveSystem::restoreFromFile(
    const std::filesystem::path& source,
    const std::filesystem::path& destination)
{
    if (source.empty() || destination.empty()
        || source.lexically_normal() == destination.lexically_normal())
    {
        return metadataError(SaveErrorCode::InvalidArgument, destination,
                             "Distinct source and destination paths are required for save restoration.");
    }

    std::string contents;
    auto result = m_storage.read(source, contents);
    if (!result.succeeded())
        return result;

    SaveValue document;
    result = m_codec.decode(contents, document);
    if (!result.succeeded())
        return withDocumentPath(result, source);

    SaveMetadata parsedMetadata;
    bool metadataFound = false;
    result = decodeMetadata(document, source, parsedMetadata, metadataFound);
    if (!result.succeeded())
        return result;

    GameState probe;
    result = m_manager.deserialize(document, probe);
    if (!result.succeeded())
        return withDocumentPath(result, source);

    // Write the exact validated bytes, preserving unknown optional sections and
    // legacy representation while relying on SaveFileStorage's atomic replacement.
    return m_storage.write(destination, contents);
}

SaveOperationResult SaveSystem::copyFileAtomically(
    const std::filesystem::path& source,
    const std::filesystem::path& destination)
{
    if (source.empty() || destination.empty()
        || source.lexically_normal() == destination.lexically_normal())
    {
        return metadataError(SaveErrorCode::InvalidArgument, destination,
                             "Distinct source and destination paths are required for an atomic file copy.");
    }

    std::string contents;
    const auto readResult = m_storage.read(source, contents);
    if (!readResult.succeeded())
        return readResult;

    return m_storage.write(destination, contents);
}

SaveOperationResult SaveSystem::writeMetadata(
    const std::filesystem::path& path,
    const SaveMetadata& metadata)
{
    if (!isValidMetadata(metadata))
        return metadataError(SaveErrorCode::InvalidArgument, path,
                             "Save metadata is invalid.");

    std::string contents;
    auto result = m_storage.read(path, contents);
    if (!result.succeeded())
        return result;

    SaveValue document;
    result = m_codec.decode(contents, document);
    if (!result.succeeded())
        return result;

    SaveMetadata existing;
    bool found = false;
    result = decodeMetadata(document, path, existing, found);
    if (!result.succeeded())
        return result;
    (void)existing;
    (void)found;

    if (!document.is_object()
        || document.find("sections") == document.end()
        || !document.at("sections").is_object())
        return metadataError(SaveErrorCode::InvalidSaveStructure, path,
                             "Save document has no valid sections object.");

    document["metadata"] = encodeMetadata(metadata);

    std::string updatedContents;
    result = m_codec.encode(document, updatedContents);
    if (!result.succeeded())
        return result;

    return m_storage.write(path, updatedContents);
}
