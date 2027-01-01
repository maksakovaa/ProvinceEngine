#include "SaveSlotManager.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iterator>
#include <cctype>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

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

bool filesHaveSameContents(
    const std::filesystem::path& left,
    const std::filesystem::path& right)
{
    std::ifstream leftInput(left, std::ios::binary);
    std::ifstream rightInput(right, std::ios::binary);
    if (!leftInput || !rightInput)
        return false;

    return std::equal(
        std::istreambuf_iterator<char>(leftInput),
        std::istreambuf_iterator<char>(),
        std::istreambuf_iterator<char>(rightInput),
        std::istreambuf_iterator<char>());
}

class SlotOperationLock final
{
public:
    explicit SlotOperationLock(const std::filesystem::path& slotPath)
        : m_lockPath(slotPath)
    {
        // The first operation on a new save directory must be able to create
        // its lock file. SaveSystem used to create this directory later, while
        // writing the save itself; locking now happens before that write.
        std::error_code directoryError;
        std::filesystem::create_directories(m_lockPath.parent_path(), directoryError);
        if (directoryError)
        {
            m_result = slotError(SaveErrorCode::FileWriteFailed,
                m_lockPath.parent_path().string(),
                "Could not create the save directory for the slot lock: "
                    + directoryError.message());
            return;
        }

        m_lockPath += ".lock";
#ifdef _WIN32
        m_handle = CreateFileW(m_lockPath.c_str(), GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (m_handle == INVALID_HANDLE_VALUE)
        {
            m_result = slotError(SaveErrorCode::FileWriteFailed, m_lockPath.string(),
                "Could not open the slot operation lock.");
            return;
        }
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(m_handle, &info)
            || (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0)
        {
            CloseHandle(m_handle);
            m_handle = INVALID_HANDLE_VALUE;
            m_result = slotError(SaveErrorCode::InvalidArgument, m_lockPath.string(),
                "The slot operation lock must be a regular non-reparse file.");
            return;
        }
        OVERLAPPED overlapped{};
        if (!LockFileEx(m_handle, LOCKFILE_EXCLUSIVE_LOCK, 0, MAXDWORD, MAXDWORD, &overlapped))
        {
            CloseHandle(m_handle);
            m_handle = INVALID_HANDLE_VALUE;
            m_result = slotError(SaveErrorCode::FileWriteFailed, m_lockPath.string(),
                "Could not acquire the slot operation lock.");
            return;
        }
        m_locked = true;
#else
        m_fd = ::open(m_lockPath.c_str(), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (m_fd < 0)
        {
            m_result = slotError(SaveErrorCode::FileWriteFailed, m_lockPath.string(),
                "Could not open the slot operation lock: " + std::string(std::strerror(errno)));
            return;
        }
        struct stat info{};
        if (::fstat(m_fd, &info) != 0 || !S_ISREG(info.st_mode))
        {
            ::close(m_fd);
            m_fd = -1;
            m_result = slotError(SaveErrorCode::InvalidArgument, m_lockPath.string(),
                "The slot operation lock must be a regular file.");
            return;
        }
        while (::flock(m_fd, LOCK_EX) != 0)
        {
            if (errno == EINTR) continue;
            const std::string message = std::strerror(errno);
            ::close(m_fd);
            m_fd = -1;
            m_result = slotError(SaveErrorCode::FileWriteFailed, m_lockPath.string(),
                "Could not acquire the slot operation lock: " + message);
            return;
        }
        m_locked = true;
#endif
    }

    ~SlotOperationLock()
    {
#ifdef _WIN32
        if (m_locked)
        {
            OVERLAPPED overlapped{};
            UnlockFileEx(m_handle, 0, MAXDWORD, MAXDWORD, &overlapped);
        }
        if (m_handle != INVALID_HANDLE_VALUE) CloseHandle(m_handle);
#else
        if (m_fd >= 0)
        {
            if (m_locked) ::flock(m_fd, LOCK_UN);
            ::close(m_fd);
        }
#endif
    }

    SlotOperationLock(const SlotOperationLock&) = delete;
    SlotOperationLock& operator=(const SlotOperationLock&) = delete;
    bool acquired() const noexcept { return m_locked; }
    const SaveOperationResult& result() const noexcept { return m_result; }

private:
    std::filesystem::path m_lockPath;
    SaveOperationResult m_result;
    bool m_locked = false;
#ifdef _WIN32
    HANDLE m_handle = INVALID_HANDLE_VALUE;
#else
    int m_fd = -1;
#endif
};

bool isWhitespaceOnly(std::string_view value) noexcept
{
    return std::all_of(value.begin(), value.end(), [](unsigned char ch)
    {
        return std::isspace(ch) != 0;
    });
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

bool SaveSlotManager::isValidTitle(std::string_view title) noexcept
{
    return !title.empty() && !isWhitespaceOnly(title);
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

SaveOperationResult SaveSlotManager::createWithMetadata(
    std::string_view slotId,
    std::string_view title,
    const GameState& state)
{
    SaveMetadata metadata;
    metadata.title = std::string(title);
    metadata.gameVersion = m_gameVersion;
    metadata.createdAt = currentUnixTime();
    metadata.updatedAt = metadata.createdAt;

    return m_saveSystem.save(pathFor(slotId), state, metadata);
}

SaveOperationResult SaveSlotManager::create(
    std::string_view slotId,
    std::string_view title,
    const GameState& state)
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId)
        || !isValidTitle(title))
    {
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A save directory, valid slot ID and non-empty title are required.");
    }




    SlotOperationLock operationLock(pathFor(slotId));
    if (!operationLock.acquired()) return operationLock.result();

    const auto path = pathFor(slotId);
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path, error);
    if (!error && status.type() != std::filesystem::file_type::not_found)
    {
        return slotError(SaveErrorCode::InvalidArgument, path.string(),
                         "A save slot with this ID already exists.");
    }
    if (error != std::errc::no_such_file_or_directory && error)
    {
        return slotError(SaveErrorCode::FileReadFailed, path.string(),
                         "Save slot path could not be inspected: " + error.message());
    }

    return createWithMetadata(slotId, title, state);
}

SaveOperationResult SaveSlotManager::save(
    std::string_view slotId,
    const GameState& state)
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A save directory and a valid slot ID are required.");





    SlotOperationLock operationLock(pathFor(slotId));
    if (!operationLock.acquired()) return operationLock.result();

    const auto path = pathFor(slotId);
    SaveMetadata metadata;
    bool metadataFound = false;

    // This method already owns the slot lock. Do not call exists(), which
    // acquires the same non-recursive inter-process lock.
    std::error_code slotErrorCode;
    const auto slotStatus = std::filesystem::symlink_status(path, slotErrorCode);
    const bool slotExists = !slotErrorCode
        && std::filesystem::is_regular_file(slotStatus);
    if (slotExists)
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

    const auto path = pathFor(slotId);
    std::error_code directoryError;
    if (std::filesystem::is_directory(m_saveDirectory, directoryError) && !directoryError)
    {
        SlotOperationLock operationLock(path);
        if (!operationLock.acquired()) return operationLock.result();
        return m_saveSystem.load(path, state);
    }
    return m_saveSystem.load(path, state);
}

SaveOperationResult SaveSlotManager::readMetadata(
    std::string_view slotId,
    SaveMetadata& metadata) const
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A save directory and a valid slot ID are required.");

    const auto path = pathFor(slotId);
    std::error_code directoryError;
    if (std::filesystem::is_directory(m_saveDirectory, directoryError) && !directoryError)
    {
        SlotOperationLock operationLock(path);
        if (!operationLock.acquired()) return operationLock.result();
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
        || !isValidTitle(newTitle))
    {
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A valid slot ID and a non-empty title are required.");
    }




    SlotOperationLock operationLock(pathFor(slotId));
    if (!operationLock.acquired()) return operationLock.result();

    const auto path = pathFor(slotId);
    SaveMetadata metadata;
    bool metadataFound = false;
    auto result = m_saveSystem.readMetadata(path, metadata, metadataFound);
    if (!result.succeeded())
        return result;
    if (!metadataFound)
        metadata = legacyMetadata(slotId, path);

    metadata.title = std::string(newTitle);
    return m_saveSystem.writeMetadata(path, metadata);
}

bool SaveSlotManager::inspectSlot(
    std::string_view slotId,
    SaveSlotInfo& info) const
{
    const auto path = pathFor(slotId);
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path, error);
    if (error || !std::filesystem::is_regular_file(status))
        return false;

    SaveSlotInfo parsed;
    parsed.id = std::string(slotId);
    parsed.fileSize = std::filesystem::file_size(path, error);
    if (error)
        return false;

    parsed.lastModified = std::filesystem::last_write_time(path, error);
    if (error)
        return false;

    SaveMetadata metadata;
    bool metadataFound = false;
    const auto metadataResult = m_saveSystem.readMetadata(
        path, metadata, metadataFound);

    if (metadataResult.succeeded() && metadataFound)
    {
        parsed.title = metadata.title;
        parsed.gameVersion = metadata.gameVersion;
        parsed.createdAt = metadata.createdAt;
        parsed.updatedAt = metadata.updatedAt;
        parsed.metadataStatus = SaveSlotMetadataStatus::Valid;
    }
    else
    {
        const auto fallback = legacyMetadata(slotId, path);
        parsed.title = fallback.title;
        parsed.gameVersion = fallback.gameVersion;
        parsed.createdAt = fallback.createdAt;
        parsed.updatedAt = fallback.updatedAt;
        parsed.metadataStatus = metadataResult.succeeded()
            ? SaveSlotMetadataStatus::Legacy
            : SaveSlotMetadataStatus::Invalid;
    }

    info = std::move(parsed);
    return true;
}

SaveOperationResult SaveSlotManager::getInfo(
    std::string_view slotId,
    SaveSlotInfo& info) const
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A valid slot ID and a non-empty title are required.");

    const auto readInfo = [&]() -> SaveOperationResult {
        SaveSlotInfo parsed;
        if (!inspectSlot(slotId, parsed))
        {
            return slotError(SaveErrorCode::SaveSlotNotFound,
                             pathFor(slotId).string(),
                             "Save slot does not exist or is not a regular file.");
        }

        info = std::move(parsed);
        return {};
    };

    std::error_code directoryError;
    if (std::filesystem::is_directory(m_saveDirectory, directoryError) && !directoryError)
    {
        SlotOperationLock operationLock(pathFor(slotId));
        if (!operationLock.acquired()) return operationLock.result();

        // Keep the lock alive through the complete metadata and file-info read.
        return readInfo();
    }

    return readInfo();
}
bool SaveSlotManager::exists(std::string_view slotId) const
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return false;

    const auto path = pathFor(slotId);
    std::error_code directoryError;
    if (std::filesystem::is_directory(m_saveDirectory, directoryError) && !directoryError)
    {
        SlotOperationLock operationLock(path);
        if (!operationLock.acquired()) return false;
        std::error_code error;
        const auto status = std::filesystem::symlink_status(path, error);
        return !error && std::filesystem::is_regular_file(status);
    }
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path, error);
    return !error && std::filesystem::is_regular_file(status);
}

SaveSlotListResult SaveSlotManager::list(SaveSlotSortOrder order) const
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
        if (entryError == std::errc::no_such_file_or_directory)
        {
            // Atomic replacement may remove a temporary directory entry after
            // the iterator observed it but before its status can be queried.
            iterator.increment(error);
            continue;
        }
        if (entryError)
        {
            return SaveSlotListResult(slotError(
                SaveErrorCode::FileReadFailed, entry.path().string(),
                "Directory entry could not be inspected: " + entryError.message()));
        }

        if (std::filesystem::is_regular_file(status)
            && entry.path().extension() == ".sav")
        {
            const std::string id = entry.path().stem().string();
            if (isValidSlotId(id))
            {
                SlotOperationLock operationLock(entry.path());
                if (!operationLock.acquired())
                {
                    return SaveSlotListResult(operationLock.result());
                }
                // The directory iterator may have observed this entry before
                // another process removed it and released the slot lock.
                std::error_code currentEntryError;
                const auto currentStatus = std::filesystem::symlink_status(
                    entry.path(), currentEntryError);
                if (currentEntryError == std::errc::no_such_file_or_directory
                    || (!currentEntryError
                        && currentStatus.type() == std::filesystem::file_type::not_found))
                {
                    iterator.increment(error);
                    continue;
                }
                if (currentEntryError)
                {
                    return SaveSlotListResult(slotError(
                        SaveErrorCode::FileReadFailed, entry.path().string(),
                        "Save slot path could not be inspected: "
                            + currentEntryError.message()));
                }
                if (!std::filesystem::is_regular_file(currentStatus))
                {
                    iterator.increment(error);
                    continue;
                }

                SaveSlotInfo info;
                if (!inspectSlot(id, info))
                {
                    return SaveSlotListResult(slotError(
                        SaveErrorCode::FileReadFailed, entry.path().string(),
                        "Save slot information could not be read."));
                }
                slots.push_back(std::move(info));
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

    const auto byId = [](const SaveSlotInfo& left, const SaveSlotInfo& right)
    {
        return left.id < right.id;
    };

    switch (order)
    {
    case SaveSlotSortOrder::NewestFirst:
        std::sort(slots.begin(), slots.end(),
            [&byId](const SaveSlotInfo& left, const SaveSlotInfo& right)
            {
                if (left.updatedAt != right.updatedAt)
                    return left.updatedAt > right.updatedAt;
                return byId(left, right);
            });
        break;

    case SaveSlotSortOrder::OldestFirst:
        std::sort(slots.begin(), slots.end(),
            [&byId](const SaveSlotInfo& left, const SaveSlotInfo& right)
            {
                if (left.updatedAt != right.updatedAt)
                    return left.updatedAt < right.updatedAt;
                return byId(left, right);
            });
        break;

    case SaveSlotSortOrder::IdAscending:
        std::sort(slots.begin(), slots.end(), byId);
        break;

    case SaveSlotSortOrder::IdDescending:
        std::sort(slots.begin(), slots.end(),
            [&byId](const SaveSlotInfo& left, const SaveSlotInfo& right)
            {
                return byId(right, left);
            });
        break;
    }

    return SaveSlotListResult(std::move(slots));
}

SaveOperationResult SaveSlotManager::diagnoseSlot(
    std::string_view slotId) const
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A save directory and a valid slot ID are required.");

    const auto path = pathFor(slotId);
    const auto diagnose = [&]() -> SaveOperationResult {
        // Inspect and load while the caller holds the slot lock. Otherwise a
        // concurrent remove/replace could invalidate the check before loading.
        std::error_code error;
        const auto status = std::filesystem::symlink_status(path, error);
        if (error || !std::filesystem::is_regular_file(status))
            return slotError(SaveErrorCode::SaveSlotNotFound, path.string(),
                             "Save slot does not exist or is not a regular file.");

        // Use an isolated state so diagnosis cannot mutate the live game.
        GameState probe;
        return m_saveSystem.load(path, probe);
    };

    std::error_code directoryError;
    if (std::filesystem::is_directory(m_saveDirectory, directoryError) && !directoryError)
    {
        SlotOperationLock operationLock(path);
        if (!operationLock.acquired()) return operationLock.result();
        return diagnose();
    }

    return diagnose();
}

SaveOperationResult SaveSlotManager::backupDamagedSlot(
    std::string_view slotId) const
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "A save directory and a valid slot ID are required.");

    SlotOperationLock operationLock(pathFor(slotId));
    if (!operationLock.acquired()) return operationLock.result();

    const auto source = pathFor(slotId);
    std::error_code error;
    const auto status = std::filesystem::symlink_status(source, error);
    if (error || !std::filesystem::is_regular_file(status))
        return slotError(SaveErrorCode::SaveSlotNotFound, source.string(),
                         "Damaged save slot does not exist or is not a regular file.");

    GameState probe;
    const auto loadResult = m_saveSystem.load(source, probe);
    if (loadResult.succeeded())
        return slotError(SaveErrorCode::InvalidArgument, source.string(),
                         "A readable save slot does not require a recovery backup.");

    auto backup = source;
    backup += ".corrupt.bak";
    error.clear();
    const bool copied = std::filesystem::copy_file(
        source, backup, std::filesystem::copy_options::none, error);
    if (!copied)
    {
        return slotError(SaveErrorCode::FileWriteFailed, backup.string(),
            error ? "Damaged save backup could not be created: " + error.message()
                  : "Damaged save backup already exists; it was not overwritten.");
    }


    return {};
}

SaveOperationResult SaveSlotManager::restoreSlotFromBackup(
    std::string_view slotId,
    const std::filesystem::path& backupPath,
    bool confirmReplaceDamagedSlot)
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId) || backupPath.empty())
        return slotError(SaveErrorCode::InvalidArgument, backupPath.string(),
                         "A save directory, valid slot ID and backup path are required.");



    SlotOperationLock operationLock(pathFor(slotId));
    if (!operationLock.acquired()) return operationLock.result();

    const auto target = pathFor(slotId);
    if (backupPath.lexically_normal() == target.lexically_normal())
        return slotError(SaveErrorCode::InvalidArgument, backupPath.string(),
                         "A slot cannot be restored from itself.");

    // Recovery sources must be regular files, not symlinks or special files.
    // This keeps recovery confined to an explicitly selected save document.
    std::error_code sourceError;
    const auto sourceStatus = std::filesystem::symlink_status(backupPath, sourceError);
    if (sourceError || !std::filesystem::is_regular_file(sourceStatus))
        return slotError(SaveErrorCode::InvalidArgument, backupPath.string(),
                         "The recovery source must be an existing regular file.");

    // Validate the backup before touching the destination or creating a preservation copy.
    GameState backupProbe;
    const auto backupValidation = m_saveSystem.load(backupPath, backupProbe);
    if (!backupValidation.succeeded())
        return backupValidation;

    std::error_code error;
    const auto targetStatus = std::filesystem::symlink_status(target, error);
    bool targetMissing = !error
        && targetStatus.type() == std::filesystem::file_type::not_found;
    if (error == std::errc::no_such_file_or_directory)
    {
        error.clear();
        targetMissing = true;
    }
    if (error)
        return slotError(SaveErrorCode::FileReadFailed, target.string(),
                         "The destination slot could not be inspected: " + error.message());

    if (!targetMissing)
    {
        if (!std::filesystem::is_regular_file(targetStatus))
            return slotError(SaveErrorCode::InvalidArgument, target.string(),
                             "The destination exists but is not a regular save file.");

        GameState targetProbe;
        if (m_saveSystem.load(target, targetProbe).succeeded())
            return slotError(SaveErrorCode::InvalidArgument, target.string(),
                             "A readable save slot cannot be replaced by recovery.");

        if (!confirmReplaceDamagedSlot)
            return slotError(SaveErrorCode::InvalidArgument, target.string(),
                             "Replacing a damaged slot requires explicit confirmation.");

        auto preserved = target;
        preserved += ".pre-restore.bak";
        error.clear();
        const auto preservedStatus = std::filesystem::symlink_status(preserved, error);
        const bool preservationExists = !error
            && preservedStatus.type() != std::filesystem::file_type::not_found;
        if (error == std::errc::no_such_file_or_directory)
            error.clear();
        if (error)
            return slotError(SaveErrorCode::FileReadFailed, preserved.string(),
                             "The pre-restoration backup could not be inspected: " + error.message());

        if (preservationExists)
        {
            if (!std::filesystem::is_regular_file(preservedStatus)
                || !filesHaveSameContents(target, preserved))
            {
                return slotError(SaveErrorCode::FileWriteFailed, preserved.string(),
                    "A different pre-restoration backup already exists; it was not overwritten.");
            }
            // An identical copy means a previous attempt reached the preservation
            // boundary. Allow retry after a crash before the atomic replacement.
        }
        else
        {
            const auto preserveResult = m_saveSystem.copyFileAtomically(
                target, preserved);
            if (!preserveResult.succeeded())
                return preserveResult;
        }
    }


    return m_saveSystem.restoreFromFile(backupPath, target);
}

SaveOperationResult SaveSlotManager::remove(std::string_view slotId)
{
    if (m_saveDirectory.empty() || !isValidSlotId(slotId))
        return slotError(SaveErrorCode::InvalidArgument, {},
                         "Save slot ID must contain 1-64 ASCII letters, digits, '_' or '-'.");



    SlotOperationLock operationLock(pathFor(slotId));
    if (!operationLock.acquired()) return operationLock.result();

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
