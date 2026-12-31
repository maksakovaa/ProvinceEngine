#include "SaveSlotManager.h"

#include <algorithm>
#include <chrono>
#include <system_error>
#include <utility>

namespace
{
SaveOperationResult slotError(
    SaveErrorCode code,
    std::string path,
    std::string message)
{
    return SaveOperationResult({
        SaveError{code, {}, std::move(path), std::move(message)}
    });
}

bool isSlotCharacter(char ch) noexcept
{
    return (ch >= 'a' && ch <= 'z')
        || (ch >= 'A' && ch <= 'Z')
        || (ch >= '0' && ch <= '9')
        || ch == '_' || ch == '-';
}

std::int64_t currentUnixTime()
{
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

std::int64_t toUnixTime(std::filesystem::file_time_type fileTime)
{
    using SystemClock = std::chrono::system_clock;
    const auto offset = std::chrono::duration_cast<SystemClock::duration>(
        fileTime - std::filesystem::file_time_type::clock::now());
    const auto systemTime = SystemClock::now() + offset;
    return std::chrono::duration_cast<std::chrono::seconds>(
        systemTime.time_since_epoch()).count();
}
}

SaveSlotManager::SaveSlotManager(
    SaveSystem& saveSystem,
    std::filesystem::path saveDirectory,
    std::string gameVersion)
    : m_saveSystem(saveSystem)
    , m_saveDirectory(std::move(saveDirectory))
    , m_gameVersion(std::move(gameVersion))
{
}

bool SaveSlotManager::isValidSlotId(std::string_view slotId) noexcept
{
    return !slotId.empty() && slotId.size() <= 64
        && std::all_of(slotId.begin(), slotId.end(), isSlotCharacter);
}

std::filesystem::path SaveSlotManager::pathFor(
    std::string_view slotId) const
{
    return m_saveDirectory / (std::string(slotId) + ".sav");
}

SaveMetadata SaveSlotManager::legacyMetadata(
    std::string_view slotId,
    const std::filesystem::path& path) const
{
    SaveMetadata metadata;
    metadata.title = std::string(slotId);
    metadata.gameVersion.clear();

    std::error_code error;
    const auto modified = std::filesystem::last_write_time(path, error);
    const auto fallbackTime = error ? currentUnixTime() : toUnixTime(modified);
    metadata.createdAt = fallbackTime < 0 ? 0 : fallbackTime;
    metadata.updatedAt = metadata.createdAt;
    return metadata;
}

SaveOperationResult SaveSlotManager::save(
    std::string_view slotId,
    const GameState& state)
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A save directory and a valid slot ID are required.");

    const auto path = pathFor(slotId);
    SaveMetadata metadata;
    bool metadataFound = false;

    if (exists(slotId))
    {
        const auto readResult = m_saveSystem.readMetadata(
            path, metadata, metadataFound);
        if (!readResult.succeeded())
        {
            // A corrupt slot can still be deliberately replaced by a new save.
            metadataFound = false;
        }
        else if (!metadataFound)
        {
            // Preserve a best-effort creation date when upgrading a legacy save.
            metadata = legacyMetadata(slotId, path);
            metadataFound = true;
        }
    }

    if (!metadataFound)
    {
        metadata = SaveMetadata{};
        metadata.title = std::string(slotId);
        metadata.createdAt = currentUnixTime();
    }

    metadata.gameVersion = m_gameVersion;
    metadata.updatedAt = std::max({currentUnixTime(), metadata.createdAt, metadata.updatedAt});
    return m_saveSystem.save(path, state, metadata);
}

SaveOperationResult SaveSlotManager::load(
    std::string_view slotId,
    GameState& state)
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A save directory and a valid slot ID are required.");

    return m_saveSystem.load(pathFor(slotId), state);
}

SaveOperationResult SaveSlotManager::readMetadata(
    std::string_view slotId,
    SaveMetadata& metadata) const
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A save directory and a valid slot ID are required.");

    const auto path = pathFor(slotId);
    SaveMetadata parsed;
    bool found = false;
    auto result = m_saveSystem.readMetadata(path, parsed, found);
    if (!result.succeeded())
        return result;

    if (!found)
        parsed = legacyMetadata(slotId, path);

    metadata = std::move(parsed);
    return {};
}

SaveOperationResult SaveSlotManager::rename(
    std::string_view slotId,
    std::string_view newTitle)
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId)
        || newTitle.empty())
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A valid slot ID and a non-empty title are required.");

    SaveMetadata metadata;
    auto result = readMetadata(slotId, metadata);
    if (!result.succeeded())
        return result;

    metadata.title = std::string(newTitle);
    return m_saveSystem.writeMetadata(pathFor(slotId), metadata);
}

bool SaveSlotManager::exists(std::string_view slotId) const
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return false;

    std::error_code error;
    const auto status = std::filesystem::symlink_status(pathFor(slotId), error);
    return !error && std::filesystem::is_regular_file(status);
}

SaveSlotListResult SaveSlotManager::list() const
{
    if (m_saveDirectory.empty())
        return SaveSlotListResult(slotError(
            SaveErrorCode::InvalidArgument, {}, "A save directory is required."));

    std::error_code error;
    if (!std::filesystem::exists(m_saveDirectory, error))
    {
        if (error)
        {
            return SaveSlotListResult(slotError(
                SaveErrorCode::FileReadFailed, m_saveDirectory.string(),
                "Save directory could not be inspected: " + error.message()));
        }
        return SaveSlotListResult(std::vector<SaveSlotInfo>{});
    }

    if (!std::filesystem::is_directory(m_saveDirectory, error) || error)
    {
        return SaveSlotListResult(slotError(
            SaveErrorCode::FileReadFailed, m_saveDirectory.string(),
            error ? "Save directory could not be inspected: " + error.message()
                  : "Save path is not a directory."));
    }

    std::vector<SaveSlotInfo> slots;
    std::filesystem::directory_iterator iterator(m_saveDirectory, error);
    const std::filesystem::directory_iterator end;

    while (!error && iterator != end)
    {
        const auto& entry = *iterator;
        std::error_code entryError;
        const auto status = entry.symlink_status(entryError);
        if (entryError)
            break;

        if (std::filesystem::is_regular_file(status)
            && entry.path().extension() == ".sav")
        {
            const std::string id = entry.path().stem().string();
            if (isValidSlotId(id))
            {
                const auto size = entry.file_size(entryError);
                if (entryError)
                    break;

                const auto modified = entry.last_write_time(entryError);
                if (entryError)
                    break;

                SaveMetadata metadata;
                bool metadataFound = false;
                const auto metadataResult = m_saveSystem.readMetadata(
                    entry.path(), metadata, metadataFound);

                if (!metadataResult.succeeded() || !metadataFound)
                    metadata = legacyMetadata(id, entry.path());

                slots.push_back({
                    id,
                    metadata.title,
                    metadata.gameVersion,
                    metadata.createdAt,
                    metadata.updatedAt,
                    size,
                    modified
                });
            }
        }

        iterator.increment(error);
    }

    if (error || iterator != end)
    {
        return SaveSlotListResult(slotError(
            SaveErrorCode::FileReadFailed, m_saveDirectory.string(),
            "Save directory could not be enumerated: "
                + (error ? error.message() : std::string("unknown error"))));
    }

    std::sort(slots.begin(), slots.end(),
        [](const SaveSlotInfo& left, const SaveSlotInfo& right)
        {
            return left.id < right.id;
        });

    return SaveSlotListResult(std::move(slots));
}

SaveOperationResult SaveSlotManager::remove(std::string_view slotId)
{
    if (!isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "Save slot ID must contain 1-64 ASCII letters, digits, '_' or '-'.");

    const auto path = pathFor(slotId);
    std::error_code error;
    const bool removed = std::filesystem::remove(path, error);

    if (error)
        return slotError(SaveErrorCode::FileWriteFailed, path.string(),
                         "Save slot could not be removed: " + error.message());

    if (!removed)
        return slotError(SaveErrorCode::SaveSlotNotFound, path.string(),
                         "Save slot does not exist.");

    return {};
}
