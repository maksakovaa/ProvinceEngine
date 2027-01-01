#include "Engine/Persistence/SaveFileStorage.h"

#include <atomic>
#include <barrier>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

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

std::filesystem::path testExecutablePath;

bool hasTemporarySaveFiles(const std::filesystem::path& directory);

std::string encodePath(const std::filesystem::path& path)
{
    const auto utf8Path = path.u8string();
    constexpr char digits[] = "0123456789ABCDEF";

    std::string encoded;
    encoded.reserve(utf8Path.size() * 2);
    for (const char8_t character : utf8Path)
    {
        const auto byte = static_cast<unsigned char>(character);
        encoded.push_back(digits[byte >> 4]);
        encoded.push_back(digits[byte & 0x0F]);
    }
    return encoded;
}

int hexDigitValue(char value)
{
    if (value >= '0' && value <= '9')
        return value - '0';
    if (value >= 'A' && value <= 'F')
        return value - 'A' + 10;
    if (value >= 'a' && value <= 'f')
        return value - 'a' + 10;
    return -1;
}

std::filesystem::path decodePath(std::string_view encoded)
{
    if (encoded.empty() || encoded.size() % 2 != 0)
        return {};

    std::u8string bytes;
    bytes.reserve(encoded.size() / 2);
    for (std::size_t i = 0; i < encoded.size(); i += 2)
    {
        const int high = hexDigitValue(encoded[i]);
        const int low = hexDigitValue(encoded[i + 1]);
        if (high < 0 || low < 0)
            return {};
        bytes.push_back(static_cast<char8_t>((high << 4) | low));
    }
    return std::filesystem::path(bytes);
}

int runStorageCrashChild(int argc, char* argv[])
{
    if (argc != 5 || (std::string_view(argv[4]) != "before-replace"
                      && std::string_view(argv[4]) != "after-replace"))
        return 110;

    const auto targetPath = decodePath(argv[2]);
    const auto readyPath = decodePath(argv[3]);
    if (targetPath.empty() || readyPath.empty())
        return 111;

    SaveFileStorageHooks hooks;
    hooks.replaceFile = [readyPath, phase = std::string_view(argv[4])](
        const std::filesystem::path& temporary,
        const std::filesystem::path& target) {
        if (phase == "after-replace")
        {
#ifdef _WIN32
            if (!MoveFileExW(temporary.c_str(), target.c_str(),
                             MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            {
                return SaveOperationResult({SaveError{
                    SaveErrorCode::FileWriteFailed, {}, target.string(),
                    "Crash-test replacement failed (Windows error "
                        + std::to_string(GetLastError()) + ")."}});
            }
#else
            std::error_code error;
            std::filesystem::rename(temporary, target, error);
            if (error)
                return SaveOperationResult({SaveError{
                    SaveErrorCode::FileWriteFailed, {}, target.string(), error.message()}});
#endif
        }

        {
            std::ofstream ready(readyPath, std::ios::binary);
            ready << "ready";
            ready.close();
            if (!ready.good())
                return SaveOperationResult({SaveError{
                    SaveErrorCode::FileWriteFailed, {}, readyPath.string(),
                    "Could not publish crash-test readiness signal."}});
        }

        // The parent terminates this process at this exact persistence boundary.
        while (true)
            std::this_thread::sleep_for(std::chrono::seconds(1));

        return SaveOperationResult{};
    };

    SaveFileStorage storage(std::move(hooks));
    return storage.write(targetPath, "new committed payload").succeeded() ? 0 : 112;
}

int runStorageWriterChild(int argc, char* argv[])
{
    if (argc != 7 || argv[5][0] == '\0' || argv[5][1] != '\0')
        return 90;

    const auto targetPath = decodePath(argv[2]);
    const auto gatePath = decodePath(argv[3]);
    const auto readyPath = decodePath(argv[4]);
    if (targetPath.empty() || gatePath.empty() || readyPath.empty())
        return 91;

    std::size_t payloadSize = 0;
    try
    {
        const auto parsedSize = std::stoull(argv[6]);
        if (parsedSize > 16ULL * 1024ULL * 1024ULL)
            return 92;
        payloadSize = static_cast<std::size_t>(parsedSize);
    }
    catch (...)
    {
        return 92;
    }

    {
        std::ofstream ready(readyPath, std::ios::binary);
        ready << "ready";
        ready.close();
        if (!ready.good())
            return 93;
    }

    const auto deadline = std::chrono::steady_clock::now()
        + std::chrono::seconds(30);
    while (true)
    {
        std::error_code error;
        const bool released = std::filesystem::exists(gatePath, error);
        if (error)
            return 94;
        if (released)
            break;
        if (std::chrono::steady_clock::now() >= deadline)
            return 95;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    const std::string payload(payloadSize, argv[5][0]);
    SaveFileStorage storage;
    return storage.write(targetPath, payload).succeeded() ? 0 : 95;
}

#ifdef _WIN32
using ChildProcess = HANDLE;

std::wstring quoteWindowsArgument(const std::wstring& argument)
{
    std::wstring quoted = L"\"";
    std::size_t backslashes = 0;
    for (const wchar_t character : argument)
    {
        if (character == L'\\')
        {
            ++backslashes;
            continue;
        }

        if (character == L'"')
        {
            quoted.append(backslashes * 2 + 1, L'\\');
            quoted.push_back(L'"');
        }
        else
        {
            quoted.append(backslashes, L'\\');
            quoted.push_back(character);
        }
        backslashes = 0;
    }

    quoted.append(backslashes * 2, L'\\');
    quoted.push_back(L'"');
    return quoted;
}

std::filesystem::path currentExecutablePath()
{
    std::wstring buffer(32768, L'\0');
    const DWORD length = GetModuleFileNameW(
        nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size())
        return {};
    buffer.resize(length);
    return std::filesystem::path(buffer);
}

bool launchStorageWriterProcess(
    const std::filesystem::path& executable,
    const std::filesystem::path& target,
    const std::filesystem::path& gate,
    const std::filesystem::path& ready,
    char marker,
    std::size_t payloadSize,
    ChildProcess& child)
{
    std::wstring commandLine = quoteWindowsArgument(executable.native());
    const auto appendAsciiArgument = [&commandLine](std::string_view argument) {
        commandLine.push_back(L' ');
        for (const char character : argument)
            commandLine.push_back(static_cast<wchar_t>(character));
    };

    appendAsciiArgument("--storage-child-write");
    appendAsciiArgument(encodePath(target));
    appendAsciiArgument(encodePath(gate));
    appendAsciiArgument(encodePath(ready));
    appendAsciiArgument(std::string(1, marker));
    appendAsciiArgument(std::to_string(payloadSize));

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION processInfo{};
    if (!CreateProcessW(
            executable.c_str(), commandLine.data(),
            nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
            nullptr, nullptr, &startup, &processInfo))
    {
        return false;
    }

    CloseHandle(processInfo.hThread);
    child = processInfo.hProcess;
    return true;
}

bool launchStorageCrashProcess(
    const std::filesystem::path& executable,
    const std::filesystem::path& target,
    const std::filesystem::path& ready,
    std::string_view phase,
    ChildProcess& child)
{
    std::wstring commandLine = quoteWindowsArgument(executable.native());
    const auto append = [&commandLine](std::string_view value) {
        commandLine.push_back(L' ');
        for (const char character : value)
            commandLine.push_back(static_cast<wchar_t>(character));
    };
    append("--storage-child-crash");
    append(encodePath(target));
    append(encodePath(ready));
    append(phase);

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION processInfo{};
    if (!CreateProcessW(executable.c_str(), commandLine.data(),
                        nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &startup, &processInfo))
        return false;
    CloseHandle(processInfo.hThread);
    child = processInfo.hProcess;
    return true;
}

void terminateChildProcess(ChildProcess child)
{
    TerminateProcess(child, 137);
    WaitForSingleObject(child, INFINITE);
    CloseHandle(child);
}

bool waitForChildProcess(ChildProcess child, int& exitCode)
{
    const DWORD waitResult = WaitForSingleObject(child, 60000);
    if (waitResult != WAIT_OBJECT_0)
    {
        TerminateProcess(child, 124);
        WaitForSingleObject(child, INFINITE);
        CloseHandle(child);
        exitCode = -1;
        return false;
    }

    DWORD nativeExitCode = 0;
    const BOOL readExitCode = GetExitCodeProcess(child, &nativeExitCode);
    CloseHandle(child);
    if (!readExitCode)
    {
        exitCode = -1;
        return false;
    }

    exitCode = static_cast<int>(nativeExitCode);
    return true;
}
#else
using ChildProcess = pid_t;

std::filesystem::path currentExecutablePath(const char* argv0)
{
    std::error_code error;
    const auto absolutePath = std::filesystem::absolute(argv0, error);
    return error ? std::filesystem::path(argv0) : absolutePath;
}

bool launchStorageWriterProcess(
    const std::filesystem::path& executable,
    const std::filesystem::path& target,
    const std::filesystem::path& gate,
    const std::filesystem::path& ready,
    char marker,
    std::size_t payloadSize,
    ChildProcess& child)
{
    const pid_t process = ::fork();
    if (process < 0)
        return false;
    if (process == 0)
    {
        const std::string executableArgument = executable.string();
        const std::string targetArgument = encodePath(target);
        const std::string gateArgument = encodePath(gate);
        const std::string readyArgument = encodePath(ready);
        const std::string markerArgument(1, marker);
        const std::string sizeArgument = std::to_string(payloadSize);

        char* arguments[] = {
            const_cast<char*>(executableArgument.c_str()),
            const_cast<char*>("--storage-child-write"),
            const_cast<char*>(targetArgument.c_str()),
            const_cast<char*>(gateArgument.c_str()),
            const_cast<char*>(readyArgument.c_str()),
            const_cast<char*>(markerArgument.c_str()),
            const_cast<char*>(sizeArgument.c_str()),
            nullptr
        };
        ::execv(executableArgument.c_str(), arguments);
        ::_exit(127);
    }

    child = process;
    return true;
}

bool launchStorageCrashProcess(
    const std::filesystem::path& executable,
    const std::filesystem::path& target,
    const std::filesystem::path& ready,
    std::string_view phase,
    ChildProcess& child)
{
    const pid_t process = ::fork();
    if (process < 0)
        return false;
    if (process == 0)
    {
        const std::string executableArgument = executable.string();
        const std::string targetArgument = encodePath(target);
        const std::string readyArgument = encodePath(ready);
        const std::string phaseArgument(phase);
        char* arguments[] = {
            const_cast<char*>(executableArgument.c_str()),
            const_cast<char*>("--storage-child-crash"),
            const_cast<char*>(targetArgument.c_str()),
            const_cast<char*>(readyArgument.c_str()),
            const_cast<char*>(phaseArgument.c_str()),
            nullptr
        };
        ::execv(executableArgument.c_str(), arguments);
        ::_exit(127);
    }
    child = process;
    return true;
}

void terminateChildProcess(ChildProcess child)
{
    ::kill(child, SIGKILL);
    int status = 0;
    while (::waitpid(child, &status, 0) < 0 && errno == EINTR)
    {
    }
}

bool waitForChildProcess(ChildProcess child, int& exitCode)
{
    const auto deadline = std::chrono::steady_clock::now()
        + std::chrono::seconds(60);
    int status = 0;
    while (true)
    {
        const pid_t result = ::waitpid(child, &status, WNOHANG);
        if (result == child)
            break;
        if (result < 0 && errno != EINTR)
        {
            exitCode = -1;
            return false;
        }
        if (std::chrono::steady_clock::now() >= deadline)
        {
            ::kill(child, SIGKILL);
            while (::waitpid(child, &status, 0) < 0 && errno == EINTR)
            {
            }
            exitCode = -1;
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    if (!WIFEXITED(status))
    {
        exitCode = -1;
        return false;
    }
    exitCode = WEXITSTATUS(status);
    return true;
}
#endif

void testInterprocessWrites(bool sameSlot)
{
    TemporaryDirectory directory;
    constexpr int writerCount = 4;
    constexpr std::size_t payloadSize = 512 * 1024;
    const auto gatePath = directory.path() / "release-writers.signal";
    const auto sharedTarget = directory.path() / "shared-interprocess-slot.sav";

    std::vector<std::string> payloads;
    std::vector<std::filesystem::path> readyPaths;
    std::vector<ChildProcess> children;
    payloads.reserve(writerCount);
    readyPaths.reserve(writerCount);
    children.reserve(writerCount);

    bool allProcessesStarted = true;
    for (int i = 0; i < writerCount; ++i)
    {
        const char marker = static_cast<char>('A' + i);
        payloads.emplace_back(payloadSize, marker);
        const auto target = sameSlot
            ? sharedTarget
            : directory.path() / ("interprocess-slot-" + std::to_string(i) + ".sav");
        const auto readyPath = directory.path()
            / ("writer-" + std::to_string(i) + ".ready");

        ChildProcess child{};
        if (!launchStorageWriterProcess(
                testExecutablePath, target, gatePath, readyPath,
                marker, payloadSize, child))
        {
            allProcessesStarted = false;
            break;
        }
        readyPaths.push_back(readyPath);
        children.push_back(child);
    }

    bool allProcessesReady = allProcessesStarted;
    if (allProcessesReady)
    {
        const auto readyDeadline = std::chrono::steady_clock::now()
            + std::chrono::seconds(30);
        for (const auto& readyPath : readyPaths)
        {
            while (true)
            {
                std::error_code error;
                const auto readySize = std::filesystem::file_size(readyPath, error);
                if (!error && readySize == 5)
                    break;
                if (error && error != std::errc::no_such_file_or_directory)
                {
                    allProcessesReady = false;
                    break;
                }
                if (std::chrono::steady_clock::now() >= readyDeadline)
                {
                    allProcessesReady = false;
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            if (!allProcessesReady)
                break;
        }
    }

    // Every child has signaled that it reached the barrier before release.
    {
        std::ofstream release(gatePath, std::ios::binary);
        release << "start";
        release.close();
        if (!release.good())
            allProcessesReady = false;
    }

    bool allProcessesCompleted = true;
    for (const auto child : children)
    {
        int exitCode = -1;
        if (!waitForChildProcess(child, exitCode) || exitCode != 0)
            allProcessesCompleted = false;
    }

    require(allProcessesStarted, "all independent writer processes start");
    require(allProcessesReady, "all independent writer processes reach the start barrier");
    require(allProcessesCompleted, "all independent writer processes complete successfully");

    if (sameSlot)
    {
        const auto finalContents = readRawFile(sharedTarget);
        bool matchesOneWriter = false;
        for (const auto& payload : payloads)
            matchesOneWriter = matchesOneWriter || finalContents == payload;

        require(matchesOneWriter,
                "interprocess shared slot contains one complete writer payload");
    }
    else
    {
        for (int i = 0; i < writerCount; ++i)
        {
            const auto target = directory.path()
                / ("interprocess-slot-" + std::to_string(i) + ".sav");
            require(readRawFile(target) == payloads[static_cast<std::size_t>(i)],
                    "each interprocess slot contains its own complete payload");
        }
    }

    require(!hasTemporarySaveFiles(directory.path()),
            "interprocess writes leave no temporary files");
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

SaveOperationResult injectedFailure(SaveErrorCode code, const char* message)
{
    return SaveOperationResult({SaveError{code, {}, {}, message}});
}

bool hasTemporarySaveFiles(const std::filesystem::path& directory)
{
    for (const auto& entry : std::filesystem::directory_iterator(directory))
    {
        if (entry.path().filename().string().find(".tmp-") != std::string::npos)
            return true;
    }
    return false;
}

void testFileSyncFailurePreservesCommittedSave()
{
    TemporaryDirectory directory;
    SaveFileStorage normalStorage;
    const auto path = directory.path() / "slot.sav";
    require(normalStorage.write(path, "committed old data").succeeded(),
            "initial save succeeds before injected file-sync failure");

    SaveFileStorageHooks hooks;
    hooks.syncFile = [](const std::filesystem::path&) {
        return injectedFailure(SaveErrorCode::FileDurabilityFailed,
                               "injected file sync failure");
    };
    SaveFileStorage storage(std::move(hooks));
    const auto result = storage.write(path, "uncommitted new data");

    require(!result.succeeded(), "file-sync failure is reported");
    require(result.errors().front().code == SaveErrorCode::FileDurabilityFailed,
            "file-sync failure has durability error code");
    require(readRawFile(path) == "committed old data",
            "file-sync failure preserves old committed save");
    require(!hasTemporarySaveFiles(directory.path()),
            "temporary file is cleaned after file-sync failure");
}

void testAtomicReplaceFailurePreservesCommittedSave()
{
    TemporaryDirectory directory;
    SaveFileStorage normalStorage;
    const auto path = directory.path() / "slot.sav";
    require(normalStorage.write(path, "committed old data").succeeded(),
            "initial save succeeds before injected replace failure");

    SaveFileStorageHooks hooks;
    hooks.replaceFile = [](const std::filesystem::path&,
                           const std::filesystem::path&) {
        return injectedFailure(SaveErrorCode::FileWriteFailed,
                               "injected atomic replace failure");
    };
    SaveFileStorage storage(std::move(hooks));
    const auto result = storage.write(path, "uncommitted new data");

    require(!result.succeeded(), "atomic replace failure is reported");
    require(result.errors().front().code == SaveErrorCode::FileWriteFailed,
            "replace failure has write error code");
    require(readRawFile(path) == "committed old data",
            "replace failure preserves old committed save");
    require(!hasTemporarySaveFiles(directory.path()),
            "temporary file is cleaned after replace failure");
}

void testDirectorySyncFailureReportsVisibleReplacement()
{
    TemporaryDirectory directory;
    SaveFileStorageHooks hooks;
    bool fileSynced = false;
    bool replaced = false;
    hooks.syncFile = [&](const std::filesystem::path&) {
        fileSynced = true;
        return SaveOperationResult{};
    };
    hooks.replaceFile = [&](const std::filesystem::path& temporary,
                            const std::filesystem::path& target) {
        require(fileSynced, "file is synchronized before replacement");
        std::error_code error;
        std::filesystem::rename(temporary, target, error);
        if (error)
            return injectedFailure(SaveErrorCode::FileWriteFailed,
                                   "test replacement failed");
        replaced = true;
        return SaveOperationResult{};
    };
    hooks.syncDirectory = [&](const std::filesystem::path&) {
        require(replaced, "directory sync runs after replacement");
        return injectedFailure(SaveErrorCode::FileDurabilityFailed,
                               "injected directory sync failure");
    };

    SaveFileStorage storage(std::move(hooks));
    const auto path = directory.path() / "slot.sav";
    const auto result = storage.write(path, "new visible data");

    require(!result.succeeded(), "directory-sync failure is reported");
    require(result.errors().front().code == SaveErrorCode::FileDurabilityFailed,
            "directory-sync failure has durability error code");
    require(readRawFile(path) == "new visible data",
            "replacement remains visible after directory-sync failure");
    require(!hasTemporarySaveFiles(directory.path()),
            "no temporary file remains after replacement");
}

void testConcurrentWritesToDifferentSlots()
{
    TemporaryDirectory directory;
    constexpr int writerCount = 8;
    constexpr std::size_t payloadSize = 256 * 1024;
    std::barrier start(writerCount);
    std::atomic_int failures{0};
    std::vector<std::thread> writers;
    std::vector<std::string> payloads;
    payloads.reserve(writerCount);

    for (int i = 0; i < writerCount; ++i)
        payloads.emplace_back(payloadSize, static_cast<char>('A' + i));

    for (int i = 0; i < writerCount; ++i)
    {
        writers.emplace_back([&, i] {
            SaveFileStorage storage;
            const auto path = directory.path()
                / ("parallel-slot-" + std::to_string(i) + ".sav");
            start.arrive_and_wait();
            if (!storage.write(path, payloads[static_cast<std::size_t>(i)]).succeeded())
                ++failures;
        });
    }

    for (auto& writer : writers)
        writer.join();

    require(failures.load() == 0,
            "concurrent writes to different slots all succeed");
    for (int i = 0; i < writerCount; ++i)
    {
        const auto path = directory.path()
            / ("parallel-slot-" + std::to_string(i) + ".sav");
        require(readRawFile(path) == payloads[static_cast<std::size_t>(i)],
                "each concurrent slot contains its own complete payload");
    }
    require(!hasTemporarySaveFiles(directory.path()),
            "concurrent writes leave no temporary files");
}

void testConcurrentWritesToSameSlotRemainWhole()
{
    TemporaryDirectory directory;
    constexpr int writerCount = 8;
    constexpr std::size_t payloadSize = 512 * 1024;
    std::barrier start(writerCount);
    std::atomic_int failures{0};
    std::vector<std::thread> writers;
    std::vector<std::string> payloads;
    payloads.reserve(writerCount);

    for (int i = 0; i < writerCount; ++i)
        payloads.emplace_back(payloadSize, static_cast<char>('a' + i));

    const auto path = directory.path() / "shared-slot.sav";
    for (int i = 0; i < writerCount; ++i)
    {
        writers.emplace_back([&, i] {
            SaveFileStorage storage;
            start.arrive_and_wait();
            if (!storage.write(path, payloads[static_cast<std::size_t>(i)]).succeeded())
                ++failures;
        });
    }

    for (auto& writer : writers)
        writer.join();

    require(failures.load() == 0,
            "concurrent writes to the same slot all complete");
    const auto finalContents = readRawFile(path);
    bool matchesOneWriter = false;
    for (const auto& payload : payloads)
        matchesOneWriter = matchesOneWriter || finalContents == payload;

    require(matchesOneWriter,
            "shared target contains one complete writer payload, never interleaved data");
    require(!hasTemporarySaveFiles(directory.path()),
            "same-slot concurrent writes leave no temporary files");
}

void testInterprocessWritesToDifferentSlots()
{
    testInterprocessWrites(false);
}

void testInterprocessWritesToSameSlotRemainWhole()
{
    testInterprocessWrites(true);
}

void testCrashRecoveryAtReplacementBoundary(std::string_view phase)
{
    TemporaryDirectory directory;
    SaveFileStorage storage;
    const auto target = directory.path() / "crash-recovery.sav";
    const auto ready = directory.path() / "crash-child.ready";

    require(storage.write(target, "old committed payload").succeeded(),
            "old save is committed before crash simulation");

    ChildProcess child{};
    require(launchStorageCrashProcess(
                testExecutablePath, target, ready, phase, child),
            "crash simulation child process starts");

    const auto deadline = std::chrono::steady_clock::now()
        + std::chrono::seconds(30);
    bool reachedBoundary = false;
    while (std::chrono::steady_clock::now() < deadline)
    {
        std::error_code error;
        const auto size = std::filesystem::file_size(ready, error);
        if (!error && size == 5)
        {
            reachedBoundary = true;
            break;
        }
        if (error && error != std::errc::no_such_file_or_directory)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    if (!reachedBoundary)
    {
        terminateChildProcess(child);
        require(false, "crash child reaches requested persistence boundary");
    }

    terminateChildProcess(child);

    std::string recovered;
    require(storage.read(target, recovered).succeeded(),
            "save remains readable after abrupt process termination");
    if (phase == "before-replace")
    {
        require(recovered == "old committed payload",
                "crash before replacement preserves previous committed save");
        require(hasTemporarySaveFiles(directory.path()),
                "crash before replacement may leave an ignored temporary file");
    }
    else
    {
        require(recovered == "new committed payload",
                "crash after replacement leaves the new complete save visible");
        require(!hasTemporarySaveFiles(directory.path()),
                "crash after replacement leaves no temporary save file");
    }
}

void testCrashBeforeReplacementPreservesOldSave()
{
    testCrashRecoveryAtReplacementBoundary("before-replace");
}

void testCrashAfterReplacementKeepsNewSave()
{
    testCrashRecoveryAtReplacementBoundary("after-replace");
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

int main(int argc, char* argv[])
{
    if (argc > 1 && std::string_view(argv[1]) == "--storage-child-write")
        return runStorageWriterChild(argc, argv);
    if (argc > 1 && std::string_view(argv[1]) == "--storage-child-crash")
        return runStorageCrashChild(argc, argv);

#ifdef _WIN32
    testExecutablePath = currentExecutablePath();
#else
    testExecutablePath = currentExecutablePath(argv[0]);
#endif
    require(!testExecutablePath.empty(), "test executable path is available");

    testWriteAndReadRoundTrip();
    testWriteCreatesParentDirectories();
    testEmptyFileCanBeWrittenAndRead();
    testExistingFileIsReplaced();
    testInterruptedTemporaryFileDoesNotReplaceCommittedSave();
    testFileSyncFailurePreservesCommittedSave();
    testAtomicReplaceFailurePreservesCommittedSave();
    testDirectorySyncFailureReportsVisibleReplacement();
    testConcurrentWritesToDifferentSlots();
    testConcurrentWritesToSameSlotRemainWhole();
    testInterprocessWritesToDifferentSlots();
    testInterprocessWritesToSameSlotRemainWhole();
    testCrashBeforeReplacementPreservesOldSave();
    testCrashAfterReplacementKeepsNewSave();
    testFailedReadPreservesOutput();
    testReadDirectoryFailsAndPreservesOutput();
    testInvalidPathsAreRejected();
    testWriteToDirectoryFailsWithoutRemovingDirectory();

    std::cout << "All SaveFileStorage tests passed.\n";
    return 0;
}
