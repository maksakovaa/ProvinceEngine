#include "SaveFileStorage.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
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
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace
{
std::atomic_uint64_t temporaryFileCounter{0};

SaveOperationResult makeError(
    SaveErrorCode code,
    const std::filesystem::path& path,
    std::string message)
{
    return SaveOperationResult({
        SaveError{
            code,
            {},
            path.string(),
            std::move(message)
        }
    });
}

bool isValidFilePath(const std::filesystem::path& path)
{
    return !path.empty() && !path.filename().empty();
}

std::filesystem::path makeTemporaryPath(
    const std::filesystem::path& target)
{
    const auto timestamp = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
    const auto counter = temporaryFileCounter.fetch_add(
        1, std::memory_order_relaxed);

    std::filesystem::path temporary = target;
    temporary += ".tmp-" + std::to_string(timestamp)
                 + "-" + std::to_string(counter);
    return temporary;
}

void removeTemporaryFile(const std::filesystem::path& path) noexcept;

struct TemporaryWriteResult
{
    bool created = false;
    SaveOperationResult result;
};

TemporaryWriteResult writeTemporaryFile(
    const std::filesystem::path& path,
    std::string_view contents)
{
#ifdef _WIN32
    HANDLE file = CreateFileW(
        path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS)
            return {};
        return {false, makeError(
            SaveErrorCode::FileWriteFailed, path,
            "The temporary save file could not be created (Windows error "
                + std::to_string(error) + ").")};
    }

    std::size_t offset = 0;
    while (offset < contents.size())
    {
        const auto chunkSize = static_cast<DWORD>(std::min(
            contents.size() - offset,
            static_cast<std::size_t>(std::numeric_limits<DWORD>::max())));
        DWORD written = 0;
        if (!WriteFile(file, contents.data() + offset, chunkSize,
                       &written, nullptr) || written == 0)
        {
            const DWORD error = GetLastError();
            CloseHandle(file);
            removeTemporaryFile(path);
            return {true, makeError(
                SaveErrorCode::FileWriteFailed, path,
                "The temporary save file could not be written (Windows error "
                    + std::to_string(error) + ").")};
        }
        offset += written;
    }

    if (!CloseHandle(file))
    {
        const DWORD error = GetLastError();
        removeTemporaryFile(path);
        return {true, makeError(
            SaveErrorCode::FileWriteFailed, path,
            "The temporary save file could not be closed (Windows error "
                + std::to_string(error) + ").")};
    }
#else
    const int descriptor = ::open(
        path.c_str(), O_WRONLY | O_CREAT | O_EXCL, S_IRUSR | S_IWUSR);
    if (descriptor < 0)
    {
        if (errno == EEXIST)
            return {};
        return {false, makeError(
            SaveErrorCode::FileWriteFailed, path,
            "The temporary save file could not be created: "
                + std::string(std::strerror(errno)))};
    }

    std::size_t offset = 0;
    while (offset < contents.size())
    {
        const auto chunkSize = std::min(
            contents.size() - offset,
            static_cast<std::size_t>(std::numeric_limits<ssize_t>::max()));
        const auto written = ::write(
            descriptor, contents.data() + offset, chunkSize);
        if (written < 0)
        {
            if (errno == EINTR)
                continue;
            const int error = errno;
            ::close(descriptor);
            removeTemporaryFile(path);
            return {true, makeError(
                SaveErrorCode::FileWriteFailed, path,
                "The temporary save file could not be written: "
                    + std::string(std::strerror(error)))};
        }
        if (written == 0)
        {
            ::close(descriptor);
            removeTemporaryFile(path);
            return {true, makeError(
                SaveErrorCode::FileWriteFailed, path,
                "The temporary save file write made no progress.")};
        }
        offset += static_cast<std::size_t>(written);
    }

    if (::close(descriptor) != 0)
    {
        const int error = errno;
        removeTemporaryFile(path);
        return {true, makeError(
            SaveErrorCode::FileWriteFailed, path,
            "The temporary save file could not be closed: "
                + std::string(std::strerror(error)))};
    }
#endif
    return {true, {}};
}


SaveOperationResult syncFileToDisk(
    const std::filesystem::path& path)
{
#ifdef _WIN32
    HANDLE file = CreateFileW(
        path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return makeError(SaveErrorCode::FileDurabilityFailed, path,
                         "The temporary save file could not be opened for synchronization.");
    const BOOL succeeded = FlushFileBuffers(file);
    const DWORD error = succeeded ? ERROR_SUCCESS : GetLastError();
    CloseHandle(file);
    if (!succeeded)
        return makeError(SaveErrorCode::FileDurabilityFailed, path,
                         "The temporary save file could not be synchronized (Windows error "
                             + std::to_string(error) + ").");
#else
    const int descriptor = ::open(path.c_str(), O_RDONLY);
    if (descriptor < 0)
        return makeError(SaveErrorCode::FileDurabilityFailed, path,
                         "The temporary save file could not be opened for synchronization: "
                             + std::string(std::strerror(errno)));
    const int result = ::fsync(descriptor);
    const int error = errno;
    ::close(descriptor);
    if (result != 0)
        return makeError(SaveErrorCode::FileDurabilityFailed, path,
                         "The temporary save file could not be synchronized: "
                             + std::string(std::strerror(error)));
#endif
    return {};
}

SaveOperationResult syncDirectoryToDisk(
    const std::filesystem::path& directory)
{
#ifdef _WIN32
    // MoveFileExW with MOVEFILE_WRITE_THROUGH provides the replacement
    // durability request on Windows; directory handles are not uniformly
    // flushable across supported Windows filesystems.
    (void)directory;
    return {};
#else
    const auto actualDirectory = directory.empty()
        ? std::filesystem::path(".") : directory;
    const int descriptor = ::open(actualDirectory.c_str(), O_RDONLY | O_DIRECTORY);
    if (descriptor < 0)
        return makeError(SaveErrorCode::FileDurabilityFailed, actualDirectory,
                         "The save directory could not be opened for synchronization: "
                             + std::string(std::strerror(errno)));
    const int result = ::fsync(descriptor);
    const int error = errno;
    ::close(descriptor);
    if (result != 0)
        return makeError(SaveErrorCode::FileDurabilityFailed, actualDirectory,
                         "The save directory could not be synchronized: "
                             + std::string(std::strerror(error)));
    return {};
#endif
}

SaveOperationResult replaceFileAtomically(
    const std::filesystem::path& temporary,
    const std::filesystem::path& target)
{
#ifdef _WIN32
    // Concurrent writers can briefly contend while replacing the same target.
    // Retry only transient sharing/locking errors; permanent failures are
    // returned immediately and the caller retains responsibility for cleanup.
    constexpr int maxAttempts = 32;
    DWORD lastError = ERROR_SUCCESS;
    for (int attempt = 0; attempt < maxAttempts; ++attempt)
    {
        if (MoveFileExW(temporary.c_str(), target.c_str(),
                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return {};

        lastError = GetLastError();
        if (lastError != ERROR_ACCESS_DENIED
            && lastError != ERROR_SHARING_VIOLATION
            && lastError != ERROR_LOCK_VIOLATION)
            break;

        if (attempt + 1 < maxAttempts)
            Sleep(1);
    }

    return makeError(SaveErrorCode::FileWriteFailed, target,
                     "The temporary save file could not replace the target (Windows error "
                         + std::to_string(lastError) + ").");
#else
    std::error_code error;
    std::filesystem::rename(temporary, target, error);
    if (error)
        return makeError(SaveErrorCode::FileWriteFailed, target,
                         "The temporary save file could not replace the target: "
                             + error.message());
#endif
    return {};
}

void removeTemporaryFile(const std::filesystem::path& path) noexcept
{
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}
}

SaveFileStorage::SaveFileStorage(SaveFileStorageHooks hooks)
    : m_hooks(std::move(hooks))
{
}

SaveOperationResult SaveFileStorage::read(
    const std::filesystem::path& path,
    std::string& output) const
{
    if (!isValidFilePath(path))
    {
        return makeError(
            SaveErrorCode::InvalidArgument,
            path,
            "A non-empty file path is required.");
    }

    std::error_code filesystemError;
    const bool isRegularFile =
        std::filesystem::is_regular_file(path, filesystemError);

    if (filesystemError || !isRegularFile)
    {
        return makeError(
            SaveErrorCode::FileReadFailed,
            path,
            filesystemError
                ? "The save-file path could not be inspected: "
                    + filesystemError.message()
                : "The requested path is not a regular file.");
    }

    std::ifstream input(path, std::ios::binary);
    if (!input.is_open())
    {
        return makeError(
            SaveErrorCode::FileReadFailed,
            path,
            "The save file could not be opened for reading.");
    }

    std::string contents{
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>()
    };

    if (input.bad())
    {
        return makeError(
            SaveErrorCode::FileReadFailed,
            path,
            "An error occurred while reading the save file.");
    }

    output.swap(contents);
    return {};
}

SaveOperationResult SaveFileStorage::write(
    const std::filesystem::path& path,
    std::string_view contents) const
{
    if (!isValidFilePath(path))
    {
        return makeError(
            SaveErrorCode::InvalidArgument,
            path,
            "A non-empty file path is required.");
    }

    std::error_code filesystemError;
    const auto parent = path.parent_path();

    if (!parent.empty())
    {
        std::filesystem::create_directories(parent, filesystemError);
        if (filesystemError)
        {
            return makeError(
                SaveErrorCode::FileWriteFailed,
                path,
                "The parent directory could not be created: "
                    + filesystemError.message());
        }
    }

    // Create the temporary file exclusively. A candidate is never opened
    // with truncation, so a collision cannot overwrite another writer's file.
    std::filesystem::path temporaryPath;
    bool temporaryCreated = false;

    for (int attempt = 0; attempt < 32; ++attempt)
    {
        temporaryPath = makeTemporaryPath(path);
        auto temporaryWrite = writeTemporaryFile(temporaryPath, contents);
        if (!temporaryWrite.created)
        {
            if (temporaryWrite.result.succeeded())
                continue; // Candidate already exists; try another unique name.
            return temporaryWrite.result;
        }

        temporaryCreated = true;
        if (!temporaryWrite.result.succeeded())
            return temporaryWrite.result;
        break;
    }

    if (!temporaryCreated)
    {
        return makeError(
            SaveErrorCode::FileWriteFailed,
            path,
            "A unique temporary save file could not be created.");
    }

    const auto fileSyncResult = m_hooks.syncFile
        ? m_hooks.syncFile(temporaryPath)
        : syncFileToDisk(temporaryPath);
    if (!fileSyncResult.succeeded())
    {
        removeTemporaryFile(temporaryPath);
        return fileSyncResult;
    }

    // Replacement is atomic. On Windows the operation requests write-through;
    // on POSIX the parent directory is synchronized immediately afterwards.
    const auto replaceResult = m_hooks.replaceFile
        ? m_hooks.replaceFile(temporaryPath, path)
        : replaceFileAtomically(temporaryPath, path);
    if (!replaceResult.succeeded())
    {
        removeTemporaryFile(temporaryPath);
        return replaceResult;
    }

    return m_hooks.syncDirectory
        ? m_hooks.syncDirectory(path.parent_path())
        : syncDirectoryToDisk(path.parent_path());
}
