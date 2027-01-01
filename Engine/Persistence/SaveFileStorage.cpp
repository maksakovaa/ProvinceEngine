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
    if (!MoveFileExW(temporary.c_str(), target.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return makeError(SaveErrorCode::FileWriteFailed, target,
                         "The temporary save file could not replace the target (Windows error "
                             + std::to_string(GetLastError()) + ").");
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

    // The temporary file is kept beside the target so the final rename stays
    // on the same filesystem. The application currently writes saves from a
    // single process; the counter also avoids collisions between its writes.
    std::filesystem::path temporaryPath;
    bool temporaryCreated = false;

    for (int attempt = 0; attempt < 32; ++attempt)
    {
        temporaryPath = makeTemporaryPath(path);

        filesystemError.clear();
        const bool exists = std::filesystem::exists(
            temporaryPath, filesystemError);

        if (filesystemError)
        {
            return makeError(
                SaveErrorCode::FileWriteFailed,
                path,
                "The temporary file path could not be checked: "
                    + filesystemError.message());
        }

        if (exists)
            continue;

        std::ofstream output(
            temporaryPath,
            std::ios::binary | std::ios::out | std::ios::trunc);

        if (!output.is_open())
            continue;

        temporaryCreated = true;

        std::size_t offset = 0;
        const auto maxChunk = static_cast<std::size_t>(
            std::numeric_limits<std::streamsize>::max());

        while (offset < contents.size())
        {
            const std::size_t chunkSize =
                std::min(maxChunk, contents.size() - offset);

            output.write(
                contents.data() + offset,
                static_cast<std::streamsize>(chunkSize));

            if (!output)
                break;

            offset += chunkSize;
        }

        output.flush();
        const bool writeSucceeded = output.good();
        output.close();
        const bool closeSucceeded = !output.fail();

        if (!writeSucceeded || !closeSucceeded
            || offset != contents.size())
        {
            removeTemporaryFile(temporaryPath);
            return makeError(
                SaveErrorCode::FileWriteFailed,
                path,
                "The temporary save file could not be written completely.");
        }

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
