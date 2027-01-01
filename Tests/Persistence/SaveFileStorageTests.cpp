#include "Engine/Persistence/SaveFileStorage.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

class TemporaryDirectory final
{
public:
    TemporaryDirectory()
    {
        static std::atomic_uint64_t counter{0};
        const auto timestamp = std::chrono::steady_clock::now()
                                   .time_since_epoch()
                                   .count();

        m_path = std::filesystem::temp_directory_path()
            / ("province-engine-save-storage-"
               + std::to_string(timestamp) + "-"
               + std::to_string(counter.fetch_add(1)));

        std::filesystem::create_directories(m_path);
    }

    ~TemporaryDirectory()
    {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
    }

    const std::filesystem::path& path() const noexcept
    {
        return m_path;
    }

private:
    std::filesystem::path m_path;
};

std::string readRawFile(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    return std::string(
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>());
}

void testWriteAndReadRoundTrip()
{
    TemporaryDirectory directory;
    SaveFileStorage storage;
    const auto path = directory.path() / "slot1.sav";
    const std::string source("save\0data\n", 10);

    const auto writeResult = storage.write(path, source);
    require(writeResult.succeeded(), "write succeeds");

    std::string output = "old";
    const auto readResult = storage.read(path, output);
    require(readResult.succeeded(), "read succeeds");
    require(output == source, "binary contents round-trip exactly");
}

void testWriteCreatesParentDirectories()
{
    TemporaryDirectory directory;
    SaveFileStorage storage;
    const auto path = directory.path() / "nested" / "saves" / "slot.sav";

    const auto result = storage.write(path, "content");
    require(result.succeeded(), "write creates missing parent directories");
    require(std::filesystem::is_regular_file(path),
            "save file exists in created directories");
}

void testEmptyFileCanBeWrittenAndRead()
{
    TemporaryDirectory directory;
    SaveFileStorage storage;
    const auto path = directory.path() / "empty.sav";

    const auto writeResult = storage.write(path, {});
    require(writeResult.succeeded(), "empty file write succeeds");

    std::string output = "not-empty";
    const auto readResult = storage.read(path, output);
    require(readResult.succeeded(), "empty file read succeeds");
    require(output.empty(), "empty file produces empty output");
}

void testExistingFileIsReplaced()
{
    TemporaryDirectory directory;
    SaveFileStorage storage;
    const auto path = directory.path() / "slot.sav";

    require(storage.write(path, "old contents").succeeded(),
            "initial write succeeds");
    require(storage.write(path, "new contents").succeeded(),
            "replacement write succeeds");
    require(readRawFile(path) == "new contents",
            "target contains replacement contents");
}

void testInterruptedTemporaryFileDoesNotReplaceCommittedSave()
{
    TemporaryDirectory directory;
    SaveFileStorage storage;
    const auto path = directory.path() / "slot.sav";
    const auto orphanPath = directory.path() / "slot.sav.tmp-interrupted";

    require(storage.write(path, "last committed state").succeeded(),
            "initial committed save succeeds");
    {
        std::ofstream orphan(orphanPath, std::ios::binary);
        orphan << "incomplete next save";
        require(orphan.good(), "orphan temporary file is created");
    }

    std::string loaded;
    require(storage.read(path, loaded).succeeded(),
            "committed target remains readable beside an orphan temp file");
    require(loaded == "last committed state",
            "orphan temporary file is never mistaken for the committed save");

    require(storage.write(path, "replacement committed state").succeeded(),
            "a later save succeeds despite an orphan temporary file");
    require(readRawFile(path) == "replacement committed state",
            "later save atomically replaces the committed target");
    require(readRawFile(orphanPath) == "incomplete next save",
            "unrecognized temporary residue is not modified");
}

void testFailedReadPreservesOutput()
{
    TemporaryDirectory directory;
    SaveFileStorage storage;
    const auto path = directory.path() / "missing.sav";
    std::string output = "keep this";

    const auto result = storage.read(path, output);
    require(!result.succeeded(), "reading missing file fails");
    require(result.errors().front().code == SaveErrorCode::FileReadFailed,
            "read failure code is reported");
    require(output == "keep this", "output remains unchanged on read failure");
}

void testReadDirectoryFailsAndPreservesOutput()
{
    TemporaryDirectory directory;
    SaveFileStorage storage;
    std::string output = "unchanged";

    const auto result = storage.read(directory.path(), output);
    require(!result.succeeded(), "reading a directory fails");
    require(output == "unchanged", "output remains unchanged");
}

void testInvalidPathsAreRejected()
{
    SaveFileStorage storage;
    std::string output = "unchanged";

    const auto readResult = storage.read({}, output);
    require(!readResult.succeeded(), "empty read path rejected");
    require(readResult.errors().front().code == SaveErrorCode::InvalidArgument,
            "invalid read path reports InvalidArgument");
    require(output == "unchanged", "invalid read path preserves output");

    const auto writeResult = storage.write({}, "data");
    require(!writeResult.succeeded(), "empty write path rejected");
    require(writeResult.errors().front().code == SaveErrorCode::InvalidArgument,
            "invalid write path reports InvalidArgument");
}

void testWriteToDirectoryFailsWithoutRemovingDirectory()
{
    TemporaryDirectory directory;
    SaveFileStorage storage;
    const auto targetDirectory = directory.path() / "target";
    std::filesystem::create_directories(targetDirectory);

    const auto result = storage.write(targetDirectory, "new data");
    require(!result.succeeded(), "writing over a directory fails");
    require(std::filesystem::is_directory(targetDirectory),
            "existing directory remains intact");
}
}

int main()
{
    testWriteAndReadRoundTrip();
    testWriteCreatesParentDirectories();
    testEmptyFileCanBeWrittenAndRead();
    testExistingFileIsReplaced();
    testInterruptedTemporaryFileDoesNotReplaceCommittedSave();
    testFailedReadPreservesOutput();
    testReadDirectoryFailsAndPreservesOutput();
    testInvalidPathsAreRejected();
    testWriteToDirectoryFailsWithoutRemovingDirectory();

    std::cout << "All SaveFileStorage tests passed.\n";
    return 0;
}
