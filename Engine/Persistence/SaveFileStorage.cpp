#include "SaveFileStorage.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iterator>
#include <limits>
#include <system_error>
#include <utility>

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

void removeTemporaryFile(const std::filesystem::path& path) noexcept
{
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}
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

    // On POSIX systems rename replaces an existing regular file atomically.
    // If rename fails, the old target is left untouched.
    std::filesystem::rename(temporaryPath, path, filesystemError);
    if (filesystemError)
    {
        removeTemporaryFile(temporaryPath);
        return makeError(
            SaveErrorCode::FileWriteFailed,
            path,
            "The temporary save file could not replace the target: "
                + filesystemError.message());
    }

    return {};
}
