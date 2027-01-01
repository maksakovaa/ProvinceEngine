#include "Engine/Persistence/SaveSlotManager.h"
#include "Engine/Persistence/WorldSaveSerializer.h"
#include "Engine/Persistence/TimeSaveSerializer.h"
#include "Engine/Persistence/CharactersSaveSerializer.h"
#include "Engine/Persistence/CharacterRelationshipsSaveSerializer.h"
#include "Engine/Persistence/ScenarioSaveSerializer.h"
#include "Engine/Persistence/SaveSlotSortOrder.h"
#include "Engine/Persistence/SaveSlotMetadataStatus.h"

#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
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
        const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
        m_path = std::filesystem::temp_directory_path()
            / ("province-engine-slots-" + std::to_string(timestamp)
               + "-" + std::to_string(counter.fetch_add(1)));
        std::filesystem::create_directories(m_path);
    }
    ~TemporaryDirectory()
    {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
    }
    const std::filesystem::path& path() const noexcept { return m_path; }
private:
    std::filesystem::path m_path;
};

class Fixture final
{
public:
    Fixture(
        const std::filesystem::path& directory,
        SaveFileStorageHooks hooks = {})
        : storage(std::move(hooks))
        , system(manager, codec, storage)
        , slots(system, directory, "0.1.0")
    {
        require(manager.registerSerializer(std::make_unique<WorldSaveSerializer>()).succeeded(), "register world");
        require(manager.registerSerializer(std::make_unique<TimeSaveSerializer>()).succeeded(), "register time");
        require(manager.registerSerializer(std::make_unique<CharactersSaveSerializer>()).succeeded(), "register characters");
        require(manager.registerSerializer(std::make_unique<CharacterRelationshipsSaveSerializer>()).succeeded(), "register relationships");
        require(manager.registerSerializer(std::make_unique<ScenarioSaveSerializer>()).succeeded(), "register scenarios");
        require(manager.finalizeRegistration().succeeded(), "finalize registry");
    }
    SaveManager manager;
    SaveDocumentCodec codec;
    SaveFileStorage storage;
    SaveSystem system;
    SaveSlotManager slots;
};


std::filesystem::path testExecutablePath;

std::string encodePath(const std::filesystem::path& path)
{
    const auto value = path.u8string();
    constexpr char digits[] = "0123456789ABCDEF";
    std::string result;
    for (char8_t ch : value)
    {
        const auto byte = static_cast<unsigned char>(ch);
        result.push_back(digits[byte >> 4]);
        result.push_back(digits[byte & 15]);
    }
    return result;
}

int hexValue(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

std::filesystem::path decodePath(std::string_view value)
{
    if (value.empty() || value.size() % 2) return {};
    std::u8string result;
    for (std::size_t i = 0; i < value.size(); i += 2)
    {
        const int hi = hexValue(value[i]), lo = hexValue(value[i + 1]);
        if (hi < 0 || lo < 0) return {};
        result.push_back(static_cast<char8_t>((hi << 4) | lo));
    }
    return std::filesystem::path(result);
}

int runSlotCrashChild(int argc, char* argv[])
{
    const std::string_view phase(argv[1]);
    const bool restoreMode = phase == "--restore-crash-before"
        || phase == "--restore-crash-after"
        || phase == "--restore-backup-create-crash"
        || phase == "--restore-lock-hold"
        || phase == "--restore-lock-contender"
        || phase == "--restore-load-contender"
        || phase == "--restore-metadata-contender"
        || phase == "--restore-list-contender"
        || phase == "--restore-info-contender"
        || phase == "--restore-diagnose-contender";
    if ((!restoreMode && argc != 4) || (restoreMode && argc != 5)) return 110;
    const auto directory = decodePath(argv[2]);
    const auto ready = decodePath(argv[3]);
    const auto backup = restoreMode ? decodePath(argv[4]) : std::filesystem::path{};
    if (directory.empty() || ready.empty() || (restoreMode && backup.empty())) return 111;

    SaveFileStorageHooks hooks;
    if (phase == "--restore-lock-hold")
    {
        auto preserved = directory / "slot_restore_crash.sav";
        preserved += ".pre-restore.bak";
        hooks.syncFile = [ready, preserved](
            const std::filesystem::path& temporary) {
            auto preservationPrefix = preserved.filename().native();
            preservationPrefix += std::filesystem::path(".tmp-").native();
            if (temporary.parent_path() != preserved.parent_path()
                || temporary.filename().native().rfind(preservationPrefix, 0) != 0)
                return SaveOperationResult{};
            {
                std::ofstream signal(ready, std::ios::binary);
                signal << "ready";
                signal.close();
                if (!signal.good())
                    return SaveOperationResult({SaveError{
                        SaveErrorCode::FileWriteFailed, {}, ready.string(),
                        "Could not signal restore lock ownership."}});
            }
            auto release = ready;
            release += ".release";
            while (!std::filesystem::exists(release))
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            return SaveOperationResult{};
        };
    }
    if (phase == "--restore-backup-create-crash")
    {
        auto preserved = directory / "slot_restore_crash.sav";
        preserved += ".pre-restore.bak";
        hooks.syncFile = [ready, preserved](
            const std::filesystem::path& temporary) {
            const std::string prefix = preserved.string() + ".tmp-";
            if (temporary.string().rfind(prefix, 0) != 0)
                return SaveOperationResult{};
            {
                std::ofstream signal(ready, std::ios::binary);
                signal << "ready";
                signal.close();
                if (!signal.good())
                    return SaveOperationResult({SaveError{SaveErrorCode::FileWriteFailed,
                        {}, ready.string(), "Could not signal preservation-copy boundary."}});
            }
            while (true) std::this_thread::sleep_for(std::chrono::seconds(1));
            return SaveOperationResult{};
        };
    }
    hooks.replaceFile = [ready, phase](
        const std::filesystem::path& temporary,
        const std::filesystem::path& target) {
        // Concurrent save/rename tests must use a real replacement rather
        // than the crash-test hook that deliberately pauses at this boundary.
        if (phase == "--race-save" || phase == "--race-rename"
            || phase == "--race-rename-a" || phase == "--race-rename-b")
        {
            { std::ofstream stage(ready.string() + ".stage", std::ios::trunc); stage << "inside replace hook"; }
#ifdef _WIN32
            if (!MoveFileExW(temporary.c_str(), target.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return SaveOperationResult({SaveError{SaveErrorCode::FileWriteFailed,
                    {}, target.string(), "Concurrent operation replacement failed."}});
#else
            std::error_code error;
            std::filesystem::rename(temporary, target, error);
            if (error)
                return SaveOperationResult({SaveError{SaveErrorCode::FileWriteFailed,
                    {}, target.string(), error.message()}});
#endif
            { std::ofstream stage(ready.string() + ".stage", std::ios::trunc); stage << "replacement complete"; }
            return SaveOperationResult{};
        }

        if (phase == "--restore-backup-create-crash")
            return SaveOperationResult{};

        // The lock-hold phase pauses only during file sync. Once released,
        // both the preservation copy and restored slot must use a real atomic
        // replacement so the first process can finish and release its lock.
        if (phase == "--restore-lock-hold")
        {
#ifdef _WIN32
            if (!MoveFileExW(temporary.c_str(), target.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return SaveOperationResult({SaveError{SaveErrorCode::FileWriteFailed,
                    {}, target.string(), "Lock-test replacement failed."}});
#else
            std::error_code error;
            std::filesystem::rename(temporary, target, error);
            if (error)
                return SaveOperationResult({SaveError{SaveErrorCode::FileWriteFailed,
                    {}, target.string(), error.message()}});
#endif
            return SaveOperationResult{};
        }

        // The pre-restore preservation copy must complete before the crash
        // hook pauses the subsequent replacement of the actual slot.
        const bool isPreservationCopy =
            target.filename().string().ends_with(".pre-restore.bak");
        if ((phase == "--restore-crash-before"
             || phase == "--restore-crash-after") && isPreservationCopy)
        {
#ifdef _WIN32
            if (!MoveFileExW(temporary.c_str(), target.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return SaveOperationResult({SaveError{SaveErrorCode::FileWriteFailed,
                    {}, target.string(), "Preservation-copy replacement failed."}});
#else
            std::error_code error;
            std::filesystem::rename(temporary, target, error);
            if (error)
                return SaveOperationResult({SaveError{SaveErrorCode::FileWriteFailed,
                    {}, target.string(), error.message()}});
#endif
            return SaveOperationResult{};
        }

        const bool replaceBeforeCrash = phase == "--slot-crash-after"
            || phase == "--restore-crash-after";
        if (replaceBeforeCrash)
        {
#ifdef _WIN32
            if (!MoveFileExW(temporary.c_str(), target.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return SaveOperationResult({SaveError{SaveErrorCode::FileWriteFailed,
                    {}, target.string(), "Crash-test replacement failed."}});
#else
            std::error_code error;
            std::filesystem::rename(temporary, target, error);
            if (error)
                return SaveOperationResult({SaveError{SaveErrorCode::FileWriteFailed,
                    {}, target.string(), error.message()}});
#endif
        }
        {
            std::ofstream signal(ready, std::ios::binary);
            signal << "ready";
            signal.close();
            if (!signal.good())
                return SaveOperationResult({SaveError{SaveErrorCode::FileWriteFailed,
                    {}, ready.string(), "Could not signal crash boundary."}});
        }
        while (true) std::this_thread::sleep_for(std::chrono::seconds(1));
        return SaveOperationResult{};
    };

    Fixture fixture(directory, std::move(hooks));
    if (phase == "--race-save" || phase == "--race-remove"
        || phase == "--race-rename" || phase == "--race-rename-a"
        || phase == "--race-rename-b")
    {
        { std::ofstream signal(ready, std::ios::binary); signal << "ready"; }
        auto gate = directory / "race.go";
        while (!std::filesystem::exists(gate))
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        if (phase == "--race-save")
        {
            GameState state;
            state.world.currentLocationId = "race-save-committed";
            { std::ofstream stage(ready.string() + ".stage", std::ios::trunc); stage << "calling save"; }
            const auto result = fixture.slots.save("race_slot", state);
            { std::ofstream stage(ready.string() + ".stage", std::ios::trunc); stage << "save returned"; }
            if (!result.succeeded())
            {
                std::ofstream diagnostic(ready.string() + ".result", std::ios::binary);
                diagnostic << "save failed\n";
                for (const auto& error : result.errors())
                    diagnostic << "code: " << static_cast<int>(error.code)
                               << "\npath: " << error.path
                               << "\nmessage: " << error.message << '\n';
                return 121;
            }
            return 0;
        }
        if (phase == "--race-rename")
        {
            const auto result = fixture.slots.rename("race_slot",
                phase == "--race-rename-a" ? "Rename A" :
                phase == "--race-rename-b" ? "Rename B" : "Renamed slot");
            if (result.succeeded()) return 0;

            std::ofstream diagnostic(ready.string() + ".result", std::ios::binary);
            diagnostic << "rename failed; this is expected only when remove wins the lock\n";
            const bool expectedMissingSlot = !result.errors().empty()
                && result.errors().front().code == SaveErrorCode::FileReadFailed;
            for (const auto& error : result.errors())
                diagnostic << "code: " << static_cast<int>(error.code)
                           << "\npath: " << error.path
                           << "\nmessage: " << error.message << '\n';
            return expectedMissingSlot ? 0 : 123;
        }

        const auto result = fixture.slots.remove("race_slot");
        if (!result.succeeded())
        {
            std::ofstream diagnostic(ready.string() + ".result", std::ios::binary);
            diagnostic << "remove failed\n";
            for (const auto& error : result.errors())
                diagnostic << "code: " << static_cast<int>(error.code)
                           << "\npath: " << error.path
                           << "\nmessage: " << error.message << '\n';
            return 122;
        }
        return 0;
    }
    if (phase == "--restore-lock-contender")
    {
        { std::ofstream signal(ready, std::ios::binary); signal << "ready"; }
        const auto result = fixture.slots.restoreSlotFromBackup(
            "slot_restore_crash", backup, true);
        return !result.succeeded()
            && !result.errors().empty()
            && result.errors().front().code == SaveErrorCode::InvalidArgument ? 0 : 113;
    }
    if (phase == "--restore-load-contender")
    {
        { std::ofstream signal(ready, std::ios::binary); signal << "ready"; }
        GameState loaded;
        const auto result = fixture.slots.load("slot_restore_crash", loaded);
        return result.succeeded()
            && loaded.world.currentLocationId == "single-restored-state" ? 0 : 114;
    }
    if (phase == "--restore-diagnose-contender")
    {
        { std::ofstream signal(ready, std::ios::binary); signal << "ready"; }
        const auto result = fixture.slots.diagnoseSlot("slot_restore_crash");
        return result.succeeded() ? 0 : 119;
    }
    if (phase == "--restore-metadata-contender")
    {
        { std::ofstream signal(ready, std::ios::binary); signal << "ready"; }
        SaveMetadata metadata;
        const auto result = fixture.slots.readMetadata("slot_restore_crash", metadata);
        return result.succeeded()
            && metadata.title == "Known good" ? 0 : 115;
    }
    if (phase == "--restore-list-contender")
    {
        { std::ofstream signal(ready, std::ios::binary); signal << "ready"; }
        const auto result = fixture.slots.list();
        auto diagnosticPath = ready;
        diagnosticPath += ".result";
        {
            std::ofstream diagnostic(diagnosticPath, std::ios::binary);
            diagnostic << "list succeeded: " << result.succeeded() << '\n';
            for (const auto& error : result.errors())
            {
                diagnostic << "error code: " << static_cast<int>(error.code)
                           << "\nerror path: " << error.path
                           << "\nerror message: " << error.message << '\n';
            }
            for (const auto& slot : result.slots())
            {
                diagnostic << "slot: " << slot.id
                           << ", title: " << slot.title
                           << ", metadata status: "
                           << static_cast<int>(slot.metadataStatus) << '\n';
            }
        }
        if (!result.succeeded()) return 116;
        for (const auto& slot : result.slots())
            if (slot.id == "slot_restore_crash"
                && slot.title == "Known good"
                && slot.metadataStatus == SaveSlotMetadataStatus::Valid)
                return 0;
        return 118;
    }
    if (phase == "--restore-info-contender")
    {
        { std::ofstream signal(ready, std::ios::binary); signal << "ready"; }
        SaveSlotInfo info;
        const auto result = fixture.slots.getInfo("slot_restore_crash", info);
        return result.succeeded()
            && info.title == "Known good"
            && info.metadataStatus == SaveSlotMetadataStatus::Valid ? 0 : 117;
    }
    if (restoreMode)
        return fixture.slots.restoreSlotFromBackup(
            "slot_restore_crash", backup, true).succeeded() ? 0 : 112;

    GameState replacement;
    replacement.world.currentLocationId = "new-location";
    return fixture.slots.save("slot_crash", replacement).succeeded() ? 0 : 112;
}

#ifdef _WIN32
using ChildProcess = HANDLE;
std::wstring quoteArgument(const std::wstring& value)
{
    std::wstring out = L"\"";
    std::size_t slashes = 0;
    for (wchar_t ch : value)
    {
        if (ch == L'\\') { ++slashes; continue; }
        if (ch == L'"') { out.append(slashes * 2 + 1, L'\\'); out.push_back(ch); }
        else { out.append(slashes, L'\\'); out.push_back(ch); }
        slashes = 0;
    }
    out.append(slashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}
bool launchRestoreCrash(const std::filesystem::path& directory,
                        const std::filesystem::path& ready,
                        const std::filesystem::path& backup,
                        std::string_view phase, ChildProcess& child)
{
    const std::string directoryArgument = encodePath(directory);
    const std::string readyArgument = encodePath(ready);
    const std::string backupArgument = encodePath(backup);
    std::wstring command = quoteArgument(testExecutablePath.native());
    for (const std::string_view arg : {phase, std::string_view(directoryArgument),
            std::string_view(readyArgument), std::string_view(backupArgument)})
    {
        command.push_back(L' ');
        for (char ch : arg) command.push_back(static_cast<wchar_t>(ch));
    }
    STARTUPINFOW startup{}; startup.cb = sizeof(startup);
    PROCESS_INFORMATION info{};
    if (!CreateProcessW(testExecutablePath.c_str(), command.data(), nullptr, nullptr,
                        FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &info))
        return false;
    CloseHandle(info.hThread); child = info.hProcess; return true;
}
bool launchSlotCrash(const std::filesystem::path& directory,
                     const std::filesystem::path& ready,
                     std::string_view phase, ChildProcess& child)
{
    const std::string directoryArgument = encodePath(directory);
    const std::string readyArgument = encodePath(ready);
    std::wstring command = quoteArgument(testExecutablePath.native());
    for (const std::string_view arg : {phase, std::string_view(directoryArgument),
                                       std::string_view(readyArgument)})
    {
        command.push_back(L' ');
        for (char ch : arg) command.push_back(static_cast<wchar_t>(ch));
    }
    STARTUPINFOW startup{}; startup.cb = sizeof(startup);
    PROCESS_INFORMATION info{};
    if (!CreateProcessW(testExecutablePath.c_str(), command.data(), nullptr, nullptr,
                        FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &info))
        return false;
    CloseHandle(info.hThread); child = info.hProcess; return true;
}
void killChild(ChildProcess child)
{
    TerminateProcess(child, 137);
    WaitForSingleObject(child, INFINITE);
    CloseHandle(child);
}
#else
using ChildProcess = pid_t;
bool launchRestoreCrash(const std::filesystem::path& directory,
                        const std::filesystem::path& ready,
                        const std::filesystem::path& backup,
                        std::string_view phase, ChildProcess& child)
{
    const pid_t pid = ::fork();
    if (pid < 0) return false;
    if (pid == 0)
    {
        const auto exe = testExecutablePath.string();
        const auto dir = encodePath(directory), signal = encodePath(ready);
        const auto source = encodePath(backup);
        const std::string mode(phase);
        char* args[] = {const_cast<char*>(exe.c_str()),
            const_cast<char*>(mode.c_str()), const_cast<char*>(dir.c_str()),
            const_cast<char*>(signal.c_str()), const_cast<char*>(source.c_str()), nullptr};
        ::execv(exe.c_str(), args);
        ::_exit(127);
    }
    child = pid; return true;
}
bool launchSlotCrash(const std::filesystem::path& directory,
                     const std::filesystem::path& ready,
                     std::string_view phase, ChildProcess& child)
{
    const pid_t pid = ::fork();
    if (pid < 0) return false;
    if (pid == 0)
    {
        const auto exe = testExecutablePath.string();
        const auto dir = encodePath(directory), signal = encodePath(ready);
        const std::string mode(phase);
        char* args[] = {const_cast<char*>(exe.c_str()),
            const_cast<char*>(mode.c_str()), const_cast<char*>(dir.c_str()),
            const_cast<char*>(signal.c_str()), nullptr};
        ::execv(exe.c_str(), args);
        ::_exit(127);
    }
    child = pid; return true;
}
void killChild(ChildProcess child)
{
    ::kill(child, SIGKILL);
    int status = 0;
    (void)::waitpid(child, &status, 0);
}
#endif

void testSlotCrashRecovery(std::string_view phase)
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto ready = directory.path() / "child.ready";
    Fixture initial(saveDirectory);
    GameState original;
    original.world.currentLocationId = "old-location";
    require(initial.slots.create("slot_crash", "Stable title", original).succeeded(),
            "initial slot with metadata is committed");

    ChildProcess child{};
    require(launchSlotCrash(saveDirectory, ready, phase, child),
            "SaveSlotManager crash child starts");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    bool reached = false;
    while (std::chrono::steady_clock::now() < deadline)
    {
        std::error_code error;
        if (std::filesystem::file_size(ready, error) == 5 && !error)
        { reached = true; break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (!reached)
    {
        killChild(child);
        require(false, "child reaches SaveSlotManager replacement boundary");
    }
    killChild(child);

    Fixture recovered(saveDirectory);
    GameState state;
    require(recovered.slots.load("slot_crash", state).succeeded(),
            "slot remains loadable after process termination");
    SaveMetadata metadata;
    require(recovered.slots.readMetadata("slot_crash", metadata).succeeded(),
            "slot metadata remains readable after process termination");
    require(metadata.title == "Stable title",
            "slot metadata title remains consistent across crash");

    if (phase == "--slot-crash-before")
        require(state.world.currentLocationId == "old-location",
                "crash before replacement preserves old slot state");
    else
        require(state.world.currentLocationId == "new-location",
                "crash after replacement exposes complete new slot state");
}

void testSlotCrashBeforeReplacementPreservesOldDocument()
{
    testSlotCrashRecovery("--slot-crash-before");
}

void testSlotCrashAfterReplacementKeepsNewDocument()
{
    testSlotCrashRecovery("--slot-crash-after");
}

void testConcurrentRestoreOperationsAreSerializedAcrossProcesses()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto backupPath = directory.path() / "known-good.sav";
    const auto firstReady = directory.path() / "restore-first.ready";
    const auto secondReady = directory.path() / "restore-second.ready";
    Fixture initial(saveDirectory);

    GameState recoveryState;
    recoveryState.world.currentLocationId = "single-restored-state";
    require(initial.slots.create("known_good", "Known good", recoveryState).succeeded(),
            "create recovery source for concurrent restore");
    std::filesystem::copy_file(saveDirectory / "known_good.sav", backupPath);

    const auto target = saveDirectory / "slot_restore_crash.sav";
    const std::string damaged = "{damaged before concurrent restore";
    { std::ofstream output(target, std::ios::binary); output << damaged; }

    ChildProcess first{};
    require(launchRestoreCrash(saveDirectory, firstReady, backupPath,
                               "--restore-lock-hold", first),
            "first restore process starts");
    const auto waitReady = [](const std::filesystem::path& ready,
                              ChildProcess child, const char* processName) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::error_code error;
            if (std::filesystem::file_size(ready, error) == 5 && !error)
                return true;
#ifdef _WIN32
            const DWORD waitResult = WaitForSingleObject(child, 0);
            if (waitResult == WAIT_OBJECT_0)
            {
                DWORD exitCode = 0;
                if (GetExitCodeProcess(child, &exitCode))
                    std::cerr << "DIAGNOSTIC: " << processName
                              << " exited before ready marker; exit code="
                              << exitCode << ", marker=" << ready.generic_string() << '\n';
                else
                    std::cerr << "DIAGNOSTIC: " << processName
                              << " exited before ready marker; GetExitCodeProcess failed, error="
                              << GetLastError() << '\n';
                return false;
            }
            if (waitResult == WAIT_FAILED)
            {
                std::cerr << "DIAGNOSTIC: WaitForSingleObject failed for "
                          << processName << "; error=" << GetLastError() << '\n';
                return false;
            }
#endif
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        std::error_code markerError;
        const auto markerSize = std::filesystem::file_size(ready, markerError);
        std::cerr << "DIAGNOSTIC: timeout waiting for " << processName
                  << "; marker exists=" << std::filesystem::exists(ready)
                  << ", marker size=";
        if (markerError)
            std::cerr << "unavailable (" << markerError.message() << ")";
        else
            std::cerr << markerSize;
#ifdef _WIN32
        DWORD exitCode = 0;
        if (GetExitCodeProcess(child, &exitCode))
            std::cerr << ", process exit code=" << exitCode
                      << " (STILL_ACTIVE=" << STILL_ACTIVE << ")";
        else
            std::cerr << ", GetExitCodeProcess error=" << GetLastError();
#else
        (void)child;
#endif
        std::cerr << ", marker=" << ready.generic_string() << '\n';
        return false;
    };
    if (!waitReady(firstReady, first, "first restore process"))
    {
        killChild(first);
        require(false, "first restore process holds the per-slot lock");
    }

    ChildProcess second{};
    require(launchRestoreCrash(saveDirectory, secondReady, backupPath,
                               "--restore-lock-contender", second),
            "competing restore process starts");
    if (!waitReady(secondReady, second, "competing restore process"))
    {
        killChild(first);
        killChild(second);
        require(false, "competing restore process reaches lock acquisition");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
#ifdef _WIN32
    require(WaitForSingleObject(second, 0) == WAIT_TIMEOUT,
            "second process remains blocked while first restore owns the lock");
#else
    int earlyStatus = 0;
    require(::waitpid(second, &earlyStatus, WNOHANG) == 0,
            "second process remains blocked while first restore owns the lock");
#endif

    { std::ofstream release(firstReady.string() + ".release", std::ios::binary); release << "go"; }
#ifdef _WIN32
    require(WaitForSingleObject(first, 30000) == WAIT_OBJECT_0,
            "first restore process completes after lock release");
    DWORD firstExit = 1;
    GetExitCodeProcess(first, &firstExit);
    CloseHandle(first);
    require(firstExit == 0, "first restore commits successfully");
    require(WaitForSingleObject(second, 30000) == WAIT_OBJECT_0,
            "second restore process completes after acquiring released lock");
    DWORD secondExit = 1;
    GetExitCodeProcess(second, &secondExit);
    CloseHandle(second);
    require(secondExit == 0,
            "second restore observes healthy committed slot and refuses replacement");
#else
    int firstStatus = 0;
    require(::waitpid(first, &firstStatus, 0) == first && WIFEXITED(firstStatus)
                && WEXITSTATUS(firstStatus) == 0,
            "first restore commits successfully");
    int secondStatus = 0;
    require(::waitpid(second, &secondStatus, 0) == second && WIFEXITED(secondStatus)
                && WEXITSTATUS(secondStatus) == 0,
            "second restore observes healthy committed slot and refuses replacement");
#endif

    Fixture verified(saveDirectory);
    GameState restored;
    require(verified.slots.load("slot_restore_crash", restored).succeeded(),
            "slot remains loadable after competing restore operations");
    require(restored.world.currentLocationId == "single-restored-state",
            "competing restores publish only the validated recovery state");
}


void testConcurrentSaveAndRemoveAreSerializedAcrossProcesses()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto saveReady = directory.path() / "race-save.ready";
    const auto removeReady = directory.path() / "race-remove.ready";
    Fixture initial(saveDirectory);
    GameState initialState;
    initialState.world.currentLocationId = "initial-state";
    require(initial.slots.create("race_slot", "Race slot", initialState).succeeded(),
            "create initial slot for concurrent save/remove");

    ChildProcess saver{}, remover{};
    require(launchSlotCrash(saveDirectory, saveReady, "--race-save", saver),
            "concurrent save process starts");
    require(launchSlotCrash(saveDirectory, removeReady, "--race-remove", remover),
            "concurrent remove process starts");

    const auto waitReady = [](const std::filesystem::path& marker, ChildProcess child) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::error_code error;
            if (std::filesystem::file_size(marker, error) == 5 && !error) return true;
#ifdef _WIN32
            if (WaitForSingleObject(child, 0) == WAIT_OBJECT_0) return false;
#else
            int status = 0;
            if (::waitpid(child, &status, WNOHANG) == child) return false;
#endif
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    if (!waitReady(saveReady, saver) || !waitReady(removeReady, remover))
    {
        killChild(saver);
        killChild(remover);
        require(false, "concurrent save/remove processes reach the start gate");
    }

    { std::ofstream gate(saveDirectory / "race.go", std::ios::binary); gate << "go"; }
#ifdef _WIN32
    const DWORD saveWait = WaitForSingleObject(saver, 30000);
    const DWORD saveWaitError = saveWait == WAIT_FAILED ? GetLastError() : ERROR_SUCCESS;
    DWORD saveExit = 1;
    if (saveWait == WAIT_OBJECT_0)
        GetExitCodeProcess(saver, &saveExit);

    std::ifstream stageInput(saveReady.string() + ".stage", std::ios::binary);
    std::ifstream diagnosticInput(saveReady.string() + ".result", std::ios::binary);
    const std::string stageContents(
        std::istreambuf_iterator<char>(stageInput), {});
    const std::string childDiagnostic(
        std::istreambuf_iterator<char>(diagnosticInput), {});
    const std::string saveWaitMessage =
        "concurrent save process completes; wait=" + std::to_string(saveWait)
        + "; waitError=" + std::to_string(saveWaitError)
        + "; stage=" + stageContents
        + "; child diagnostic=" + childDiagnostic;

    if (saveWait != WAIT_OBJECT_0)
    {
        TerminateProcess(saver, 124);
        WaitForSingleObject(saver, INFINITE);
    }
    CloseHandle(saver);
    require(saveWait == WAIT_OBJECT_0, saveWaitMessage.c_str());
    if (saveExit != 0)
    {
        std::ifstream diagnostic(saveReady.string() + ".result", std::ios::binary);
        std::cerr << "Concurrent save child exit code: " << saveExit << '\n'
                  << std::string(std::istreambuf_iterator<char>(diagnostic), {}) << '\n';
    }
    require(saveExit == 0, "concurrent save succeeds");
    require(WaitForSingleObject(remover, 30000) == WAIT_OBJECT_0,
            "concurrent remove process completes");
    DWORD removeExit = 1;
    GetExitCodeProcess(remover, &removeExit);
    CloseHandle(remover);
    require(removeExit == 0, "concurrent remove succeeds");
#else
    int saveStatus = 0, removeStatus = 0;
    const bool saveCompleted = ::waitpid(saver, &saveStatus, 0) == saver
        && WIFEXITED(saveStatus) && WEXITSTATUS(saveStatus) == 0;
    if (!saveCompleted)
    {
        std::ifstream diagnostic(saveReady.string() + ".result", std::ios::binary);
        std::cerr << "Concurrent save child status: " << saveStatus << '\n'
                  << std::string(std::istreambuf_iterator<char>(diagnostic), {}) << '\n';
    }
    require(saveCompleted, "concurrent save succeeds");
    require(::waitpid(remover, &removeStatus, 0) == remover
                && WIFEXITED(removeStatus) && WEXITSTATUS(removeStatus) == 0,
            "concurrent remove succeeds");
#endif

    Fixture verified(saveDirectory);
    if (verified.slots.exists("race_slot"))
    {
        GameState finalState;
        require(verified.slots.load("race_slot", finalState).succeeded(),
                "slot left by concurrent save/remove remains loadable");
        require(finalState.world.currentLocationId == "race-save-committed",
                "concurrent save/remove never exposes a partial document");
        SaveMetadata metadata;
        require(verified.slots.readMetadata("race_slot", metadata).succeeded()
                    && metadata.title == "race_slot",
                "save recreated after remove has consistent default metadata");
    }
}

void testConcurrentRenameAndRemoveAreSerializedAcrossProcesses()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto renameReady = directory.path() / "race-rename.ready";
    const auto removeReady = directory.path() / "race-remove.ready";
    Fixture initial(saveDirectory);
    GameState initialState;
    initialState.world.currentLocationId = "initial-state";
    require(initial.slots.create("race_slot", "Race slot", initialState).succeeded(),
            "create initial slot for concurrent rename/remove");

    ChildProcess renamer{}, remover{};
    require(launchSlotCrash(saveDirectory, renameReady, "--race-rename", renamer),
            "concurrent rename process starts");
    require(launchSlotCrash(saveDirectory, removeReady, "--race-remove", remover),
            "concurrent remove process starts");

    const auto waitReady = [](const std::filesystem::path& marker, ChildProcess child) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::error_code error;
            if (std::filesystem::file_size(marker, error) == 5 && !error) return true;
#ifdef _WIN32
            if (WaitForSingleObject(child, 0) == WAIT_OBJECT_0) return false;
#else
            int status = 0;
            if (::waitpid(child, &status, WNOHANG) == child) return false;
#endif
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    if (!waitReady(renameReady, renamer) || !waitReady(removeReady, remover))
    {
        killChild(renamer);
        killChild(remover);
        require(false, "concurrent rename/remove processes reach the start gate");
    }

    { std::ofstream gate(saveDirectory / "race.go", std::ios::binary); gate << "go"; }
#ifdef _WIN32
    const DWORD renameWait = WaitForSingleObject(renamer, 30000);
    DWORD renameExit = 1;
    if (renameWait == WAIT_OBJECT_0)
        GetExitCodeProcess(renamer, &renameExit);
    if (renameWait != WAIT_OBJECT_0)
    {
        TerminateProcess(renamer, 124);
        WaitForSingleObject(renamer, INFINITE);
    }
    CloseHandle(renamer);
    require(renameWait == WAIT_OBJECT_0, "concurrent rename process completes");
    if (renameExit != 0)
    {
        std::ifstream diagnostic(renameReady.string() + ".result", std::ios::binary);
        std::cerr << "Concurrent rename child exit code: " << renameExit << '\n'
                  << std::string(std::istreambuf_iterator<char>(diagnostic), {}) << '\n';
    }
    require(renameExit == 0, "concurrent rename succeeds or observes removed slot");

    require(WaitForSingleObject(remover, 30000) == WAIT_OBJECT_0,
            "concurrent remove process completes");
    DWORD removeExit = 1;
    GetExitCodeProcess(remover, &removeExit);
    CloseHandle(remover);
    require(removeExit == 0, "concurrent remove succeeds");
#else
    int renameStatus = 0, removeStatus = 0;
    const bool renameCompleted = ::waitpid(renamer, &renameStatus, 0) == renamer
        && WIFEXITED(renameStatus) && WEXITSTATUS(renameStatus) == 0;
    if (!renameCompleted)
    {
        std::ifstream diagnostic(renameReady.string() + ".result", std::ios::binary);
        std::cerr << "Concurrent rename child status: " << renameStatus << '\n'
                  << std::string(std::istreambuf_iterator<char>(diagnostic), {}) << '\n';
    }
    require(renameCompleted, "concurrent rename succeeds or observes removed slot");
    require(::waitpid(remover, &removeStatus, 0) == remover
                && WIFEXITED(removeStatus) && WEXITSTATUS(removeStatus) == 0,
            "concurrent remove succeeds");
#endif

    Fixture verified(saveDirectory);
    require(!verified.slots.exists("race_slot"),
            "concurrent rename/remove leaves the slot removed");
    const auto listed = verified.slots.list(SaveSlotSortOrder::IdAscending);
    require(listed.succeeded() && listed.slots().empty(),
            "concurrent rename/remove leaves no visible save slot");
}


void testConcurrentRenameAndSaveAreSerializedAcrossProcesses()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto renameReady = directory.path() / "race-rename.ready";
    const auto saveReady = directory.path() / "race-save.ready";
    Fixture initial(saveDirectory);
    GameState initialState;
    initialState.world.currentLocationId = "initial-state";
    require(initial.slots.create("race_slot", "Race slot", initialState).succeeded(),
            "create initial slot for concurrent rename/save");

    ChildProcess renamer{}, saver{};
    require(launchSlotCrash(saveDirectory, renameReady, "--race-rename", renamer),
            "concurrent rename process starts for rename/save");
    require(launchSlotCrash(saveDirectory, saveReady, "--race-save", saver),
            "concurrent save process starts for rename/save");

    const auto waitReady = [](const std::filesystem::path& marker, ChildProcess child) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::error_code error;
            if (std::filesystem::file_size(marker, error) == 5 && !error) return true;
#ifdef _WIN32
            if (WaitForSingleObject(child, 0) == WAIT_OBJECT_0) return false;
#else
            int status = 0;
            if (::waitpid(child, &status, WNOHANG) == child) return false;
#endif
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    if (!waitReady(renameReady, renamer) || !waitReady(saveReady, saver))
    {
        killChild(renamer);
        killChild(saver);
        require(false, "concurrent rename/save processes reach the start gate");
    }

    { std::ofstream gate(saveDirectory / "race.go", std::ios::binary); gate << "go"; }
#ifdef _WIN32
    const DWORD renameWait = WaitForSingleObject(renamer, 30000);
    DWORD renameExit = 1;
    if (renameWait == WAIT_OBJECT_0)
        GetExitCodeProcess(renamer, &renameExit);
    if (renameWait != WAIT_OBJECT_0)
    {
        TerminateProcess(renamer, 124);
        WaitForSingleObject(renamer, INFINITE);
    }
    CloseHandle(renamer);
    require(renameWait == WAIT_OBJECT_0, "concurrent rename/save rename process completes");
    require(renameExit == 0, "concurrent rename/save rename succeeds");

    const DWORD saveWait = WaitForSingleObject(saver, 30000);
    DWORD saveExit = 1;
    if (saveWait == WAIT_OBJECT_0)
        GetExitCodeProcess(saver, &saveExit);
    if (saveWait != WAIT_OBJECT_0)
    {
        TerminateProcess(saver, 124);
        WaitForSingleObject(saver, INFINITE);
    }
    CloseHandle(saver);
    require(saveWait == WAIT_OBJECT_0, "concurrent rename/save save process completes");
    require(saveExit == 0, "concurrent rename/save save succeeds");
#else
    int renameStatus = 0, saveStatus = 0;
    const bool renameCompleted = ::waitpid(renamer, &renameStatus, 0) == renamer
        && WIFEXITED(renameStatus) && WEXITSTATUS(renameStatus) == 0;
    require(renameCompleted, "concurrent rename/save rename succeeds");
    const bool saveCompleted = ::waitpid(saver, &saveStatus, 0) == saver
        && WIFEXITED(saveStatus) && WEXITSTATUS(saveStatus) == 0;
    require(saveCompleted, "concurrent rename/save save succeeds");
#endif

    Fixture verified(saveDirectory);
    GameState finalState;
    require(verified.slots.load("race_slot", finalState).succeeded(),
            "slot remains loadable after concurrent rename/save");
    require(finalState.world.currentLocationId == "race-save-committed",
            "concurrent rename/save never exposes a partial document");
    SaveMetadata metadata;
    require(verified.slots.readMetadata("race_slot", metadata).succeeded()
                && metadata.title == "Renamed slot",
            "concurrent rename/save preserves the renamed title");
}

void testConcurrentRenamesAreSerializedAcrossProcesses()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto firstReady = directory.path() / "race-rename-a.ready";
    const auto secondReady = directory.path() / "race-rename-b.ready";
    Fixture initial(saveDirectory);
    GameState initialState;
    initialState.world.currentLocationId = "initial-state";
    require(initial.slots.create("race_slot", "Race slot", initialState).succeeded(),
            "create initial slot for concurrent rename/rename");

    ChildProcess first{}, second{};
    require(launchSlotCrash(saveDirectory, firstReady, "--race-rename-a", first),
            "first concurrent rename process starts");
    require(launchSlotCrash(saveDirectory, secondReady, "--race-rename-b", second),
            "second concurrent rename process starts");

    const auto waitReady = [](const std::filesystem::path& marker, ChildProcess child) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::error_code error;
            if (std::filesystem::file_size(marker, error) == 5 && !error) return true;
#ifdef _WIN32
            if (WaitForSingleObject(child, 0) == WAIT_OBJECT_0) return false;
#else
            int status = 0;
            if (::waitpid(child, &status, WNOHANG) == child) return false;
#endif
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    if (!waitReady(firstReady, first) || !waitReady(secondReady, second))
    {
        killChild(first);
        killChild(second);
        require(false, "concurrent rename/rename processes reach the start gate");
    }

    { std::ofstream gate(saveDirectory / "race.go", std::ios::binary); gate << "go"; }
#ifdef _WIN32
    const DWORD firstWait = WaitForSingleObject(first, 30000);
    DWORD firstExit = 1;
    if (firstWait == WAIT_OBJECT_0) GetExitCodeProcess(first, &firstExit);
    if (firstWait != WAIT_OBJECT_0)
    {
        TerminateProcess(first, 124);
        WaitForSingleObject(first, INFINITE);
    }
    CloseHandle(first);
    require(firstWait == WAIT_OBJECT_0, "first concurrent rename process completes");
    require(firstExit == 0, "first concurrent rename succeeds");

    const DWORD secondWait = WaitForSingleObject(second, 30000);
    DWORD secondExit = 1;
    if (secondWait == WAIT_OBJECT_0) GetExitCodeProcess(second, &secondExit);
    if (secondWait != WAIT_OBJECT_0)
    {
        TerminateProcess(second, 124);
        WaitForSingleObject(second, INFINITE);
    }
    CloseHandle(second);
    require(secondWait == WAIT_OBJECT_0, "second concurrent rename process completes");
    require(secondExit == 0, "second concurrent rename succeeds");
#else
    int firstStatus = 0, secondStatus = 0;
    require(::waitpid(first, &firstStatus, 0) == first
                && WIFEXITED(firstStatus) && WEXITSTATUS(firstStatus) == 0,
            "first concurrent rename succeeds");
    require(::waitpid(second, &secondStatus, 0) == second
                && WIFEXITED(secondStatus) && WEXITSTATUS(secondStatus) == 0,
            "second concurrent rename succeeds");
#endif

    Fixture verified(saveDirectory);
    GameState finalState;
    require(verified.slots.load("race_slot", finalState).succeeded(),
            "slot remains loadable after concurrent renames");
    require(finalState.world.currentLocationId == "initial-state",
            "concurrent renames preserve the save document");
    SaveMetadata metadata;
    require(verified.slots.readMetadata("race_slot", metadata).succeeded(),
            "metadata remains readable after concurrent renames");
    require(metadata.title == "Rename A" || metadata.title == "Rename B",
            "concurrent renames leave one complete committed title");
}

void testSlotReadWaitsForConcurrentRestoreAcrossProcesses()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto backupPath = directory.path() / "known-good.sav";
    const auto firstReady = directory.path() / "read-lock-first.ready";
    const auto readerReady = directory.path() / "read-lock-reader.ready";
    Fixture initial(saveDirectory);

    GameState recoveryState;
    recoveryState.world.currentLocationId = "single-restored-state";
    require(initial.slots.create("known_good", "Known good", recoveryState).succeeded(),
            "create recovery source for concurrent read");
    std::filesystem::copy_file(saveDirectory / "known_good.sav", backupPath);

    const auto target = saveDirectory / "slot_restore_crash.sav";
    { std::ofstream output(target, std::ios::binary); output << "{damaged before concurrent read"; }

    ChildProcess writer{};
    require(launchRestoreCrash(saveDirectory, firstReady, backupPath,
                               "--restore-lock-hold", writer),
            "restore writer for concurrent read starts");
    const auto waitMarker = [](const std::filesystem::path& marker,
                               std::chrono::seconds timeout) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::error_code error;
            if (std::filesystem::file_size(marker, error) == 5 && !error)
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    if (!waitMarker(firstReady, std::chrono::seconds(30)))
    {
        killChild(writer);
        require(false, "restore writer acquires lock before reader test");
    }

    ChildProcess reader{};
    require(launchRestoreCrash(saveDirectory, readerReady, backupPath,
                               "--restore-load-contender", reader),
            "competing slot reader starts");
    if (!waitMarker(readerReady, std::chrono::seconds(30)))
    {
        killChild(writer);
        killChild(reader);
        require(false, "competing slot reader reaches load call");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
#ifdef _WIN32
    require(WaitForSingleObject(reader, 0) == WAIT_TIMEOUT,
            "slot reader remains blocked while restore owns the lock");
#else
    int earlyStatus = 0;
    require(::waitpid(reader, &earlyStatus, WNOHANG) == 0,
            "slot reader remains blocked while restore owns the lock");
#endif

    auto release = firstReady;
    release += ".release";
    { std::ofstream output(release, std::ios::binary); output << "go"; }
#ifdef _WIN32
    require(WaitForSingleObject(writer, 30000) == WAIT_OBJECT_0,
            "restore writer completes after reader lock test release");
    DWORD writerExit = 1;
    GetExitCodeProcess(writer, &writerExit);
    CloseHandle(writer);
    require(writerExit == 0, "restore writer commits before reader proceeds");
    require(WaitForSingleObject(reader, 30000) == WAIT_OBJECT_0,
            "slot reader completes after restore releases lock");
    DWORD readerExit = 1;
    GetExitCodeProcess(reader, &readerExit);
    CloseHandle(reader);
    require(readerExit == 0, "slot reader observes the complete restored state");
#else
    int writerStatus = 0, readerStatus = 0;
    require(::waitpid(writer, &writerStatus, 0) == writer
                && WIFEXITED(writerStatus) && WEXITSTATUS(writerStatus) == 0,
            "restore writer commits before reader proceeds");
    require(::waitpid(reader, &readerStatus, 0) == reader
                && WIFEXITED(readerStatus) && WEXITSTATUS(readerStatus) == 0,
            "slot reader observes the complete restored state");
#endif
}


void testSlotDiagnosticWaitsForConcurrentRestoreAcrossProcesses()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto backupPath = directory.path() / "known-good.sav";
    const auto firstReady = directory.path() / "diagnose-lock-first.ready";
    const auto readerReady = directory.path() / "diagnose-lock-reader.ready";
    Fixture initial(saveDirectory);

    GameState recoveryState;
    recoveryState.world.currentLocationId = "single-restored-state";
    require(initial.slots.create("known_good", "Known good", recoveryState).succeeded(),
            "create recovery source for concurrent diagnosis");
    std::filesystem::copy_file(saveDirectory / "known_good.sav", backupPath);

    const auto target = saveDirectory / "slot_restore_crash.sav";
    { std::ofstream output(target, std::ios::binary); output << "{damaged before concurrent diagnosis"; }

    ChildProcess writer{};
    require(launchRestoreCrash(saveDirectory, firstReady, backupPath,
                               "--restore-lock-hold", writer),
            "restore writer for concurrent diagnosis starts");
    const auto waitMarker = [](const std::filesystem::path& marker,
                               std::chrono::seconds timeout) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::error_code error;
            if (std::filesystem::file_size(marker, error) == 5 && !error)
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    if (!waitMarker(firstReady, std::chrono::seconds(30)))
    {
        killChild(writer);
        require(false, "restore writer acquires lock before reader test");
    }

    ChildProcess reader{};
    require(launchRestoreCrash(saveDirectory, readerReady, backupPath,
                               "--restore-diagnose-contender", reader),
            "competing slot diagnostic starts");
    if (!waitMarker(readerReady, std::chrono::seconds(30)))
    {
        killChild(writer);
        killChild(reader);
        require(false, "competing slot diagnostic reaches diagnose call");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
#ifdef _WIN32
    require(WaitForSingleObject(reader, 0) == WAIT_TIMEOUT,
            "slot diagnosis remains blocked while restore owns the lock");
#else
    int earlyStatus = 0;
    require(::waitpid(reader, &earlyStatus, WNOHANG) == 0,
            "slot diagnosis remains blocked while restore owns the lock");
#endif

    auto release = firstReady;
    release += ".release";
    { std::ofstream output(release, std::ios::binary); output << "go"; }
#ifdef _WIN32
    require(WaitForSingleObject(writer, 30000) == WAIT_OBJECT_0,
            "restore writer completes after reader lock test release");
    DWORD writerExit = 1;
    GetExitCodeProcess(writer, &writerExit);
    CloseHandle(writer);
    require(writerExit == 0, "restore writer commits before reader proceeds");
    require(WaitForSingleObject(reader, 30000) == WAIT_OBJECT_0,
            "slot diagnosis completes after restore releases lock");
    DWORD readerExit = 1;
    GetExitCodeProcess(reader, &readerExit);
    CloseHandle(reader);
    require(readerExit == 0, "slot diagnosis observes the complete restored state");
#else
    int writerStatus = 0, readerStatus = 0;
    require(::waitpid(writer, &writerStatus, 0) == writer
                && WIFEXITED(writerStatus) && WEXITSTATUS(writerStatus) == 0,
            "restore writer commits before reader proceeds");
    require(::waitpid(reader, &readerStatus, 0) == reader
                && WIFEXITED(readerStatus) && WEXITSTATUS(readerStatus) == 0,
            "slot diagnosis observes the complete restored state");
#endif
}

void testSlotMetadataReadWaitsForConcurrentRestoreAcrossProcesses()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto backupPath = directory.path() / "known-good.sav";
    const auto writerReady = directory.path() / "metadata-lock-writer.ready";
    const auto readerReady = directory.path() / "metadata-lock-reader.ready";
    Fixture initial(saveDirectory);

    GameState recoveryState;
    recoveryState.world.currentLocationId = "single-restored-state";
    require(initial.slots.create("known_good", "Known good", recoveryState).succeeded(),
            "create recovery source for concurrent metadata read");
    std::filesystem::copy_file(saveDirectory / "known_good.sav", backupPath);

    const auto target = saveDirectory / "slot_restore_crash.sav";
    { std::ofstream output(target, std::ios::binary); output << "{damaged before metadata read"; }

    ChildProcess writer{};
    require(launchRestoreCrash(saveDirectory, writerReady, backupPath,
                               "--restore-lock-hold", writer),
            "restore writer for metadata read starts");
    const auto waitMarker = [](const std::filesystem::path& marker) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::error_code error;
            if (std::filesystem::file_size(marker, error) == 5 && !error)
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    if (!waitMarker(writerReady))
    {
        killChild(writer);
        require(false, "restore writer acquires lock before metadata read test");
    }

    ChildProcess reader{};
    require(launchRestoreCrash(saveDirectory, readerReady, backupPath,
                               "--restore-metadata-contender", reader),
            "competing metadata reader starts");
    if (!waitMarker(readerReady))
    {
        killChild(writer);
        killChild(reader);
        require(false, "metadata reader reaches readMetadata call");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
#ifdef _WIN32
    require(WaitForSingleObject(reader, 0) == WAIT_TIMEOUT,
            "metadata reader remains blocked while restore owns the lock");
#else
    int earlyStatus = 0;
    require(::waitpid(reader, &earlyStatus, WNOHANG) == 0,
            "metadata reader remains blocked while restore owns the lock");
#endif

    auto release = writerReady;
    release += ".release";
    { std::ofstream output(release, std::ios::binary); output << "go"; }
#ifdef _WIN32
    require(WaitForSingleObject(writer, 30000) == WAIT_OBJECT_0,
            "restore writer completes after metadata read lock release");
    DWORD writerExit = 1;
    GetExitCodeProcess(writer, &writerExit);
    CloseHandle(writer);
    require(writerExit == 0, "restore writer commits before metadata reader proceeds");
    require(WaitForSingleObject(reader, 30000) == WAIT_OBJECT_0,
            "metadata reader completes after restore releases lock");
    DWORD readerExit = 1;
    GetExitCodeProcess(reader, &readerExit);
    CloseHandle(reader);
    require(readerExit == 0, "metadata reader observes committed restored metadata");
#else
    int writerStatus = 0, readerStatus = 0;
    require(::waitpid(writer, &writerStatus, 0) == writer
                && WIFEXITED(writerStatus) && WEXITSTATUS(writerStatus) == 0,
            "restore writer commits before metadata reader proceeds");
    require(::waitpid(reader, &readerStatus, 0) == reader
                && WIFEXITED(readerStatus) && WEXITSTATUS(readerStatus) == 0,
            "metadata reader observes committed restored metadata");
#endif
}

void testSlotListingAndInfoWaitForConcurrentRestoreAcrossProcesses(
    std::string_view readerPhase, const char* description)
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto backupPath = directory.path() / "known-good.sav";
    const auto writerReady = directory.path() / "listing-lock-writer.ready";
    const auto readerReady = directory.path() / "listing-lock-reader.ready";
    Fixture initial(saveDirectory);

    GameState recoveryState;
    recoveryState.world.currentLocationId = "single-restored-state";
    require(initial.slots.create("known_good", "Known good", recoveryState).succeeded(),
            "create recovery source for concurrent slot listing");
    std::filesystem::copy_file(saveDirectory / "known_good.sav", backupPath);

    const auto target = saveDirectory / "slot_restore_crash.sav";
    { std::ofstream output(target, std::ios::binary); output << "{damaged before listing"; }

    ChildProcess writer{};
    require(launchRestoreCrash(saveDirectory, writerReady, backupPath,
                               "--restore-lock-hold", writer),
            "restore writer for listing/info test starts");
    const auto waitMarker = [](const std::filesystem::path& marker) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::error_code error;
            if (std::filesystem::file_size(marker, error) == 5 && !error)
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    if (!waitMarker(writerReady))
    {
        killChild(writer);
        require(false, "restore writer acquires lock before listing/info test");
    }

    ChildProcess reader{};
    require(launchRestoreCrash(saveDirectory, readerReady, backupPath,
                               readerPhase, reader),
            "competing list/info reader starts");
    if (!waitMarker(readerReady))
    {
        killChild(writer);
        killChild(reader);
        require(false, "list/info reader reaches its operation");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
#ifdef _WIN32
    const bool blocked = WaitForSingleObject(reader, 0) == WAIT_TIMEOUT;
#else
    int earlyStatus = 0;
    const bool blocked = ::waitpid(reader, &earlyStatus, WNOHANG) == 0;
#endif
    if (!blocked)
    {
        killChild(writer);
        killChild(reader);
        require(false, description);
    }

    auto release = writerReady;
    release += ".release";
    { std::ofstream output(release, std::ios::binary); output << "go"; }
#ifdef _WIN32
    require(WaitForSingleObject(writer, 30000) == WAIT_OBJECT_0,
            "restore writer completes after list/info lock release");
    DWORD writerExit = 1;
    GetExitCodeProcess(writer, &writerExit);
    CloseHandle(writer);
    require(writerExit == 0, "restore writer commits before list/info proceeds");
    require(WaitForSingleObject(reader, 30000) == WAIT_OBJECT_0,
            "list/info reader completes after restore releases lock");
    DWORD readerExit = 1;
    GetExitCodeProcess(reader, &readerExit);
    CloseHandle(reader);
    if (readerExit != 0)
    {
        std::cerr << "Concurrent reader phase " << readerPhase
                  << " exited with code " << readerExit << '\n';
    }
    if (readerExit != 0 && readerPhase == "--restore-list-contender")
    {
        auto diagnosticPath = readerReady;
        diagnosticPath += ".result";
        std::ifstream diagnostic(diagnosticPath, std::ios::binary);
        if (diagnostic)
            std::cerr << diagnostic.rdbuf();
        else
            std::cerr << "List reader diagnostic file was not created.\n";
    }
    require(readerExit == 0, "list/info reader observes committed slot metadata");
#else
    int writerStatus = 0, readerStatus = 0;
    require(::waitpid(writer, &writerStatus, 0) == writer
                && WIFEXITED(writerStatus) && WEXITSTATUS(writerStatus) == 0,
            "restore writer commits before list/info proceeds");
    require(::waitpid(reader, &readerStatus, 0) == reader
                && WIFEXITED(readerStatus) && WEXITSTATUS(readerStatus) == 0,
            "list/info reader observes committed slot metadata");
#endif
}

void testSlotListingWaitsForConcurrentRestoreAcrossProcesses()
{
    testSlotListingAndInfoWaitForConcurrentRestoreAcrossProcesses(
        "--restore-list-contender",
        "slot listing remains blocked while restore owns the lock");
}

void testSlotInfoWaitsForConcurrentRestoreAcrossProcesses()
{
    testSlotListingAndInfoWaitForConcurrentRestoreAcrossProcesses(
        "--restore-info-contender",
        "slot info remains blocked while restore owns the lock");
}

void testRestoreCrashRecovery(std::string_view phase)
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto backupPath = directory.path() / "known-good.sav";
    const auto ready = directory.path() / "restore-child.ready";
    Fixture initial(saveDirectory);

    GameState recoveryState;
    recoveryState.world.currentLocationId = "restored-after-crash";
    require(initial.slots.create("known_good", "Known good", recoveryState).succeeded(),
            "create known-good recovery source");
    std::filesystem::copy_file(saveDirectory / "known_good.sav", backupPath);

    const auto target = saveDirectory / "slot_restore_crash.sav";
    const auto preserved = std::filesystem::path(target.string() + ".pre-restore.bak");
    const std::string damaged = "{damaged slot before interrupted restore";
    { std::ofstream output(target, std::ios::binary); output << damaged; }

    ChildProcess child{};
    require(launchRestoreCrash(saveDirectory, ready, backupPath, phase, child),
            "restore crash child starts");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    bool reached = false;
    while (std::chrono::steady_clock::now() < deadline)
    {
        std::error_code error;
        if (std::filesystem::file_size(ready, error) == 5 && !error)
        { reached = true; break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (!reached)
    {
        killChild(child);
        require(false, "restore child reaches the atomic replacement boundary");
    }
    killChild(child);

    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    require(readBytes(preserved) == damaged,
            "completed pre-restore copy remains byte-identical after process crash");

    Fixture recovered(saveDirectory);
    GameState state;
    if (phase == "--restore-crash-before")
    {
        require(readBytes(target) == damaged,
                "crash before replacement leaves damaged destination untouched");
        const auto retried = recovered.slots.restoreSlotFromBackup(
            "slot_restore_crash", backupPath, true);
        require(retried.succeeded(),
                "retry accepts the identical preservation copy from interrupted attempt");
    }
    else
    {
        require(recovered.slots.load("slot_restore_crash", state).succeeded(),
                "crash after replacement leaves a loadable restored slot");
        require(state.world.currentLocationId == "restored-after-crash",
                "crash after replacement exposes complete restored state");
        const auto repeated = recovered.slots.restoreSlotFromBackup(
            "slot_restore_crash", backupPath, true);
        require(!repeated.succeeded(),
                "repeat restore does not replace an already healthy slot");
    }

    require(recovered.slots.load("slot_restore_crash", state).succeeded(),
            "slot is loadable after recovery or retry");
    require(state.world.currentLocationId == "restored-after-crash",
            "recovered slot contains complete known-good state");
    SaveMetadata metadata;
    require(recovered.slots.readMetadata("slot_restore_crash", metadata).succeeded(),
            "restored metadata remains readable after process termination");
    require(metadata.title == "Known good",
            "restored slot preserves source backup metadata");
    require(readBytes(backupPath) == readBytes(saveDirectory / "known_good.sav"),
            "recovery source remains byte-for-byte unchanged");
    require(readBytes(preserved) == damaged,
            "retries and completed restore never alter pre-restore backup");
}

void testRestoreCrashDuringPreservationCopyCanBeRetried()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";
    const auto backupPath = directory.path() / "known-good.sav";
    const auto ready = directory.path() / "preservation-child.ready";
    Fixture initial(saveDirectory);

    GameState recoveryState;
    recoveryState.world.currentLocationId = "restored-after-preservation-crash";
    require(initial.slots.create("known_good", "Known good", recoveryState).succeeded(),
            "create known-good source for preservation-copy crash");
    std::filesystem::copy_file(saveDirectory / "known_good.sav", backupPath);

    const auto target = saveDirectory / "slot_restore_crash.sav";
    const auto preserved = std::filesystem::path(target.string() + ".pre-restore.bak");
    const std::string damaged = "{damaged bytes during preservation copy";
    { std::ofstream output(target, std::ios::binary); output << damaged; }

    ChildProcess child{};
    require(launchRestoreCrash(saveDirectory, ready, backupPath,
                               "--restore-backup-create-crash", child),
            "preservation-copy crash child starts");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    bool reached = false;
    while (std::chrono::steady_clock::now() < deadline)
    {
        std::error_code error;
        if (std::filesystem::file_size(ready, error) == 5 && !error)
        { reached = true; break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (!reached)
    {
        killChild(child);
        require(false, "child reaches temporary preservation-file synchronization");
    }
    killChild(child);

    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    require(readBytes(target) == damaged,
            "interrupted preservation copy leaves damaged original unchanged");
    require(!std::filesystem::exists(preserved),
            "incomplete preservation temporary is never published as backup");

    bool orphanTemporaryFound = false;
    for (const auto& entry : std::filesystem::directory_iterator(saveDirectory))
        if (entry.path().filename().string().find(
                "slot_restore_crash.sav.pre-restore.bak.tmp-") == 0)
            orphanTemporaryFound = true;
    require(orphanTemporaryFound,
            "process interruption leaves an unpublished temporary artifact");

    Fixture recovered(saveDirectory);
    const auto retried = recovered.slots.restoreSlotFromBackup(
        "slot_restore_crash", backupPath, true);
    require(retried.succeeded(),
            "retry creates preservation copy and completes restoration");
    require(readBytes(preserved) == damaged,
            "retry publishes exact original bytes as preservation backup");

    GameState restored;
    require(recovered.slots.load("slot_restore_crash", restored).succeeded(),
            "slot loads after retry");
    require(restored.world.currentLocationId == "restored-after-preservation-crash",
            "retry restores complete known-good state");
}

void testRestoreCrashBeforeReplacementCanBeRetried()
{
    testRestoreCrashRecovery("--restore-crash-before");
}

void testRestoreCrashAfterReplacementIsComplete()
{
    testRestoreCrashRecovery("--restore-crash-after");
}

void testSaveLoadAndOverwriteMetadata()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path() / "saves");
    GameState first;
    first.world.currentLocationId = "beach";
    require(fixture.slots.save("slot_1", first).succeeded(), "create slot");

    SaveMetadata created;
    require(fixture.slots.readMetadata("slot_1", created).succeeded(), "read created metadata");
    require(created.title == "slot_1", "new slot title defaults to ID");
    require(created.gameVersion == "0.1.0", "new slot records game version");
    require(created.createdAt > 0 && created.updatedAt >= created.createdAt, "new slot timestamps set");

    GameState loaded;
    require(fixture.slots.load("slot_1", loaded).succeeded(), "load slot");
    require(loaded.world.currentLocationId == "beach", "slot restores state");

    GameState replacement;
    replacement.world.currentLocationId = "city";
    require(fixture.slots.save("slot_1", replacement).succeeded(), "overwrite slot");

    SaveMetadata overwritten;
    require(fixture.slots.readMetadata("slot_1", overwritten).succeeded(), "read overwritten metadata");
    require(overwritten.title == "slot_1", "overwrite preserves title");
    require(overwritten.createdAt == created.createdAt, "overwrite preserves creation date");
    require(overwritten.updatedAt >= created.updatedAt, "overwrite updates last-save date");
    require(overwritten.gameVersion == "0.1.0", "overwrite records current game version");
    require(fixture.slots.load("slot_1", loaded).succeeded(), "load overwritten slot");
    require(loaded.world.currentLocationId == "city", "overwritten data restored");
}

void testRenamePreservesSaveDates()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    require(fixture.slots.save("renamed", state).succeeded(), "save before rename");

    SaveMetadata before;
    require(fixture.slots.readMetadata("renamed", before).succeeded(), "read before rename");
    require(fixture.slots.rename("renamed", "Новая глава").succeeded(), "rename slot");

    SaveMetadata after;
    require(fixture.slots.readMetadata("renamed", after).succeeded(), "read after rename");
    require(after.title == "Новая глава", "new title stored");
    require(after.createdAt == before.createdAt, "rename preserves creation date");
    require(after.updatedAt == before.updatedAt, "rename preserves last-save date");

    const auto list = fixture.slots.list();
    require(list.succeeded() && list.slots().size() == 1, "renamed slot listed");
    require(list.slots()[0].title == "Новая глава", "slot info contains title");
    require(list.slots()[0].gameVersion == "0.1.0", "slot info contains game version");
}

void testLegacySaveIsListedAndCanBeRenamed()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    state.world.currentLocationId = "legacy";
    const auto path = directory.path() / "legacy.sav";
    require(fixture.system.save(path, state).succeeded(), "create old-format save without metadata");

    const auto list = fixture.slots.list();
    require(list.succeeded() && list.slots().size() == 1, "legacy slot remains listed");
    require(list.slots()[0].title == "legacy", "legacy title falls back to slot ID");
    require(list.slots()[0].gameVersion.empty(), "legacy game version is unknown");
    require(list.slots()[0].createdAt > 0 && list.slots()[0].updatedAt > 0,
            "legacy dates fall back to file timestamp");

    require(fixture.slots.rename("legacy", "Старое сохранение").succeeded(),
            "legacy slot can be renamed");
    SaveMetadata metadata;
    require(fixture.slots.readMetadata("legacy", metadata).succeeded(), "read upgraded legacy metadata");
    require(metadata.title == "Старое сохранение", "legacy title updated");
    require(metadata.gameVersion.empty(), "rename does not invent legacy game version");

    const auto legacyCreatedAt = metadata.createdAt;
    require(fixture.slots.save("legacy", state).succeeded(),
            "overwrite legacy slot");
    SaveMetadata upgraded;
    require(fixture.slots.readMetadata("legacy", upgraded).succeeded(),
            "read upgraded slot metadata");
    require(upgraded.createdAt == legacyCreatedAt,
            "upgrading legacy slot preserves estimated creation date");
    require(upgraded.title == "Старое сохранение",
            "upgrading legacy slot preserves renamed title");
    require(upgraded.gameVersion == "0.1.0",
            "upgrading legacy slot records current game version");
}

void testLegacyScenarioSlotLoadsAndUpgradesOnSave()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());

    GameState legacyState;
    legacyState.world.currentLocationId = "legacy-town";
    ScenarioInstanceState instance;
    instance.instanceId = "legacy-instance";
    instance.scenarioId = "province_intro";
    instance.scenarioVersion = 1;
    ScriptFrame frame(
        "province_intro", "resume", "", VariableStore{}, VariableStore{}, 1);
    require(instance.execution.push(std::move(frame)),
            "legacy scenario execution frame is valid");
    instance.waitState = ContinueWait(
        "A line from an older save.", "after_line");
    legacyState.scenarios.instances.push_back(std::move(instance));

    SaveValue legacyDocument;
    require(fixture.manager.serialize(legacyState, legacyDocument).succeeded(),
            "serialize base state for legacy slot fixture");
    auto& scenarioSection = legacyDocument["sections"]["scenarios"];
    scenarioSection["schemaVersion"] = 1;
    auto& legacyWait = scenarioSection["data"]["instances"][0]["waitState"];
    legacyWait = {
        {"kind", "continue"},
        {"text", "A line from an older save."},
        {"resumePointId", "after_line"}
    };

    std::string legacyContents;
    require(fixture.codec.encode(legacyDocument, legacyContents).succeeded(),
            "encode legacy slot document");
    const auto legacyPath = directory.path() / "legacy_scenario.sav";
    require(fixture.storage.write(legacyPath, legacyContents).succeeded(),
            "write legacy slot file");

    const auto listed = fixture.slots.list(SaveSlotSortOrder::IdAscending);
    require(listed.succeeded() && listed.slots().size() == 1,
            "legacy scenario slot appears in slot list");
    require(listed.slots().front().metadataStatus == SaveSlotMetadataStatus::Legacy,
            "legacy scenario slot is marked as having legacy metadata");

    GameState restored;
    require(fixture.slots.load("legacy_scenario", restored).succeeded(),
            "SaveSlotManager loads old scenario slot");
    require(restored.world.currentLocationId == "legacy-town",
            "legacy slot restores world state");
    require(restored.scenarios.instances.size() == 1,
            "legacy slot restores scenario instance");
    const auto& restoredWait = std::get<ContinueWait>(
        restored.scenarios.instances.front().waitState);
    require(restoredWait.currentLine() != nullptr
                && restoredWait.currentLine()->text == "A line from an older save.",
            "legacy slot migrates saved dialogue text");

    SaveMetadata beforeUpgrade;
    require(fixture.slots.readMetadata("legacy_scenario", beforeUpgrade).succeeded(),
            "read fallback metadata before upgrade");
    require(beforeUpgrade.title == "legacy_scenario",
            "legacy slot title falls back to slot ID");

    require(fixture.slots.save("legacy_scenario", restored).succeeded(),
            "saving loaded legacy slot upgrades the file");

    SaveMetadata upgradedMetadata;
    require(fixture.slots.readMetadata("legacy_scenario", upgradedMetadata).succeeded(),
            "read metadata after legacy slot upgrade");
    require(upgradedMetadata.title == beforeUpgrade.title,
            "legacy slot title is preserved during upgrade");
    require(upgradedMetadata.createdAt == beforeUpgrade.createdAt,
            "estimated legacy creation date is preserved during upgrade");
    require(upgradedMetadata.gameVersion == "0.1.0",
            "upgraded slot records current game version");

    std::string upgradedContents;
    require(fixture.storage.read(legacyPath, upgradedContents).succeeded(),
            "read upgraded slot bytes");
    SaveValue upgradedDocument;
    require(fixture.codec.decode(upgradedContents, upgradedDocument).succeeded(),
            "decode upgraded slot document");
    require(upgradedDocument["sections"]["scenarios"]["schemaVersion"] == 2,
            "upgraded slot stores current scenario schema");
    require(upgradedDocument["sections"]["scenarios"]["data"]["instances"][0]
                ["waitState"]["kind"] == "text_sequence",
            "upgraded slot stores migrated text sequence");
}

void testCreateWithTitleAndDuplicateRejection()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    state.world.currentLocationId = "library";

    const auto emptyTitle = fixture.slots.create("empty_title", "   ", state);
    require(!emptyTitle.succeeded(), "whitespace-only title rejected");

    require(fixture.slots.create("manual_1", "Моё сохранение", state).succeeded(),
            "create slot with user title");
    require(fixture.slots.exists("manual_1"), "created slot exists");

    SaveSlotInfo info;
    require(fixture.slots.getInfo("manual_1", info).succeeded(),
            "get info for created slot");
    require(info.id == "manual_1", "slot info contains ID");
    require(info.title == "Моё сохранение", "slot info contains custom title");
    require(info.gameVersion == "0.1.0", "slot info contains game version");
    require(info.metadataStatus == SaveSlotMetadataStatus::Valid,
            "created slot metadata is valid");

    const auto duplicate = fixture.slots.create("manual_1", "Другое название", state);
    require(!duplicate.succeeded(), "duplicate slot creation rejected");
    require(duplicate.errors().front().code == SaveErrorCode::InvalidArgument,
            "duplicate creation has InvalidArgument");

    SaveMetadata metadata;
    require(fixture.slots.readMetadata("manual_1", metadata).succeeded(),
            "read metadata after duplicate create");
    require(metadata.title == "Моё сохранение",
            "duplicate create did not overwrite existing title");
}

void testGetInfoForMissingSlotDoesNotMutateOutput()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    SaveSlotInfo info;
    info.id = "keep";
    info.title = "keep title";

    const auto result = fixture.slots.getInfo("missing", info);
    require(!result.succeeded(), "getInfo fails for missing slot");
    require(result.errors().front().code == SaveErrorCode::SaveSlotNotFound,
            "missing getInfo reports SaveSlotNotFound");
    require(info.id == "keep" && info.title == "keep title",
            "getInfo leaves output unchanged on failure");
}

void testLegacyAndInvalidMetadataStatuses()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    require(fixture.system.save(directory.path() / "legacy.sav", state).succeeded(),
            "create legacy save");

    std::ofstream(directory.path() / "invalid.sav")
        << R"({"formatVersion":1,"metadata":{"metadataVersion":99,"title":"bad","gameVersion":"0.1.0","createdAt":1,"updatedAt":1},"sections":{}})";

    const auto result = fixture.slots.list(SaveSlotSortOrder::IdAscending);
    require(result.succeeded() && result.slots().size() == 2,
            "legacy and invalid slots remain visible");

    require(result.slots()[0].id == "invalid", "invalid slot first by ID");
    require(result.slots()[0].metadataStatus == SaveSlotMetadataStatus::Invalid,
            "corrupt metadata is marked Invalid");
    require(result.slots()[0].title == "invalid",
            "invalid metadata uses safe fallback title");

    require(result.slots()[1].id == "legacy", "legacy slot second by ID");
    require(result.slots()[1].metadataStatus == SaveSlotMetadataStatus::Legacy,
            "missing metadata is marked Legacy");
}

void testSortOrders()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;

    require(fixture.slots.create("older", "Older", state).succeeded(),
            "create older slot");
    require(fixture.slots.create("newer", "Newer", state).succeeded(),
            "create newer slot");

    SaveMetadata older;
    SaveMetadata newer;
    require(fixture.slots.readMetadata("older", older).succeeded(),
            "read older metadata");
    require(fixture.slots.readMetadata("newer", newer).succeeded(),
            "read newer metadata");

    older.createdAt = 100;
    older.updatedAt = 200;
    newer.createdAt = 300;
    newer.updatedAt = 400;
    require(fixture.system.writeMetadata(directory.path() / "older.sav", older).succeeded(),
            "set older timestamp");
    require(fixture.system.writeMetadata(directory.path() / "newer.sav", newer).succeeded(),
            "set newer timestamp");

    const auto defaultOrder = fixture.slots.list();
    const auto newest = fixture.slots.list(SaveSlotSortOrder::NewestFirst);
    const auto oldest = fixture.slots.list(SaveSlotSortOrder::OldestFirst);
    const auto ascending = fixture.slots.list(SaveSlotSortOrder::IdAscending);
    const auto descending = fixture.slots.list(SaveSlotSortOrder::IdDescending);

    require(defaultOrder.succeeded() && defaultOrder.slots()[0].id == "newer",
            "default list order is NewestFirst");
    require(newest.succeeded() && newest.slots()[0].id == "newer",
            "NewestFirst sorts by updatedAt descending");
    require(oldest.succeeded() && oldest.slots()[0].id == "older",
            "OldestFirst sorts by updatedAt ascending");
    require(ascending.succeeded() && ascending.slots()[0].id == "newer",
            "IdAscending sorts IDs ascending");
    require(descending.succeeded() && descending.slots()[0].id == "older",
            "IdDescending sorts IDs descending");
}

void testSlotIdValidationAndPathTraversalRejection()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    for (const std::string invalid : {"", "../outside", "a/b", "white space", "bad.sav"})
    {
        const auto result = fixture.slots.save(invalid, state);
        require(!result.succeeded(), "invalid slot ID rejected");
        require(result.errors().front().code == SaveErrorCode::InvalidArgument, "invalid slot ID error code");
    }
    require(!fixture.slots.exists("../outside"), "path traversal is not a slot");
}

void testExistsAndSortedList()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    require(fixture.slots.save("slot_b", state).succeeded(), "save slot b");
    require(fixture.slots.save("slot_a", state).succeeded(), "save slot a");
    require(fixture.slots.exists("slot_a"), "exists finds regular save");
    require(!fixture.slots.exists("missing"), "exists reports missing slot");

    const auto result = fixture.slots.list(SaveSlotSortOrder::IdAscending);
    require(result.succeeded(), "list succeeds");
    require(result.slots().size() == 2, "list includes two slots");
    require(result.slots()[0].id == "slot_a" && result.slots()[1].id == "slot_b", "list sorted by ID");
    require(result.slots()[0].fileSize > 0, "list includes file size");
}

void testListIgnoresUnrelatedFiles()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    std::ofstream(directory.path() / "notes.txt") << "ignore";
    std::ofstream(directory.path() / "invalid id.sav") << "ignore";
    GameState state;
    require(fixture.slots.save("valid", state).succeeded(), "save valid slot");
    const auto result = fixture.slots.list();
    require(result.succeeded(), "list with unrelated files succeeds");
    require(result.slots().size() == 1 && result.slots()[0].id == "valid", "only valid .sav slot files are listed");
}

void testMissingDirectoryListsAsEmpty()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path() / "not-created");
    const auto result = fixture.slots.list();
    require(result.succeeded(), "missing directory is an empty slot collection");
    require(result.slots().empty(), "no slots in missing directory");
}

void testCorruptSlotDoesNotChangeLiveState()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    std::ofstream(directory.path() / "broken.sav") << "{broken";
    GameState live;
    live.world.currentLocationId = "keep";
    const auto result = fixture.slots.load("broken", live);
    require(!result.succeeded(), "corrupt slot rejected");
    require(live.world.currentLocationId == "keep", "corrupt slot does not mutate live state");
    require(fixture.slots.exists("broken"), "corrupt slot is retained");
}

void testWriteFailureDoesNotReportSuccessfulSave()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    const auto blockedPath = directory.path() / "blocked.sav";
    std::filesystem::create_directory(blockedPath);
    GameState state;
    const auto result = fixture.slots.save("blocked", state);
    require(!result.succeeded(), "cannot write save over a directory");
    require(result.errors().front().code == SaveErrorCode::FileWriteFailed,
            "write failure is propagated");
    require(std::filesystem::is_directory(blockedPath), "blocking directory remains intact");
}

void testSlotMetadataRemainsConsistentWhenSaveReplacementFails()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";

    Fixture normal(saveDirectory);
    GameState original;
    original.world.currentLocationId = "old-location";
    require(normal.slots.create("slot_atomic", "Original title", original).succeeded(),
            "create slot before injected replacement failure");

    SaveFileStorageHooks hooks;
    hooks.replaceFile = [](const std::filesystem::path&,
                           const std::filesystem::path&) {
        return SaveOperationResult({SaveError{
            SaveErrorCode::FileWriteFailed, {}, {},
            "injected slot replacement failure"}});
    };
    Fixture failing(saveDirectory, std::move(hooks));

    GameState replacement;
    replacement.world.currentLocationId = "new-location";
    const auto saveResult = failing.slots.save("slot_atomic", replacement);
    require(!saveResult.succeeded(),
            "slot save reports replacement failure");

    GameState restored;
    require(normal.slots.load("slot_atomic", restored).succeeded(),
            "old slot remains loadable after failed replacement");
    require(restored.world.currentLocationId == "old-location",
            "failed slot save does not publish replacement game state");

    SaveMetadata metadata;
    require(normal.slots.readMetadata("slot_atomic", metadata).succeeded(),
            "slot metadata remains readable after failed save");
    require(metadata.title == "Original title",
            "failed save preserves slot title");
    require(metadata.gameVersion == "0.1.0",
            "failed save preserves slot game version");
}

void testSlotRenameFailurePreservesPreviousMetadata()
{
    TemporaryDirectory directory;
    const auto saveDirectory = directory.path() / "saves";

    Fixture normal(saveDirectory);
    GameState state;
    state.world.currentLocationId = "town";
    require(normal.slots.create("slot_rename_atomic", "Before rename", state).succeeded(),
            "create slot before injected rename failure");

    SaveFileStorageHooks hooks;
    hooks.replaceFile = [](const std::filesystem::path&,
                           const std::filesystem::path&) {
        return SaveOperationResult({SaveError{
            SaveErrorCode::FileWriteFailed, {}, {},
            "injected metadata replacement failure"}});
    };
    Fixture failing(saveDirectory, std::move(hooks));

    const auto renameResult = failing.slots.rename(
        "slot_rename_atomic", "After rename");
    require(!renameResult.succeeded(),
            "slot rename reports replacement failure");

    SaveMetadata metadata;
    require(normal.slots.readMetadata("slot_rename_atomic", metadata).succeeded(),
            "metadata remains readable after failed rename");
    require(metadata.title == "Before rename",
            "failed rename preserves previous title");

    GameState restored;
    require(normal.slots.load("slot_rename_atomic", restored).succeeded(),
            "failed metadata rename leaves save data loadable");
    require(restored.world.currentLocationId == "town",
            "failed metadata rename preserves game state");
}

void testDiagnoseSlotReturnsStructuredErrorsWithoutChangingSourceOrLiveState()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    const auto source = directory.path() / "broken.sav";
    const std::string damaged = "{broken diagnostic payload";
    {
        std::ofstream output(source, std::ios::binary);
        output.write(damaged.data(), static_cast<std::streamsize>(damaged.size()));
    }

    GameState live;
    live.world.currentLocationId = "keep-live-state";
    const auto result = fixture.slots.diagnoseSlot("broken");
    require(!result.succeeded(), "diagnosis detects malformed save");
    require(!result.errors().empty(), "diagnosis returns structured error details");
    require(result.errors().front().code == SaveErrorCode::JsonParseFailed,
            "diagnosis preserves JSON parse error code");
    require(!result.errors().front().path.empty(),
            "diagnosis identifies the damaged file path");
    require(live.world.currentLocationId == "keep-live-state",
            "diagnosis does not mutate live game state");

    std::ifstream input(source, std::ios::binary);
    const std::string after{std::istreambuf_iterator<char>(input),
                            std::istreambuf_iterator<char>()};
    require(after == damaged, "diagnosis leaves original bytes unchanged");
}

void testDiagnoseHealthyAndMissingSlots()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    require(fixture.slots.create("healthy_diagnostic", "Healthy", state).succeeded(),
            "create healthy slot for diagnosis");
    require(fixture.slots.diagnoseSlot("healthy_diagnostic").succeeded(),
            "healthy slot diagnosis succeeds");

    const auto missing = fixture.slots.diagnoseSlot("missing_diagnostic");
    require(!missing.succeeded(), "missing slot diagnosis fails");
    require(missing.errors().front().code == SaveErrorCode::SaveSlotNotFound,
            "missing slot diagnosis reports SaveSlotNotFound");
}

void testDamagedSlotBackupPreservesOriginalAndNeverOverwrites()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    const auto source = directory.path() / "broken.sav";
    const auto backup = std::filesystem::path(source.string() + ".corrupt.bak");
    const std::string damaged = "{not valid json\noriginal bytes";
    {
        std::ofstream output(source, std::ios::binary);
        output.write(damaged.data(), static_cast<std::streamsize>(damaged.size()));
    }

    const auto result = fixture.slots.backupDamagedSlot("broken");
    require(result.succeeded(), "unreadable slot is backed up");
    auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    require(readBytes(source) == damaged,
            "backup operation leaves original damaged file byte-for-byte intact");
    require(readBytes(backup) == damaged,
            "backup contains exact original damaged bytes");

    const std::string sentinel = "do not replace this backup";
    {
        std::ofstream output(backup, std::ios::binary | std::ios::trunc);
        output << sentinel;
    }
    const auto second = fixture.slots.backupDamagedSlot("broken");
    require(!second.succeeded(), "existing recovery backup is not overwritten");
    require(readBytes(backup) == sentinel,
            "existing backup remains byte-for-byte unchanged after repeated attempt");
    require(readBytes(source) == damaged,
            "repeated backup attempt still preserves original damaged save");
}

void testHealthySlotCannotBeMarkedAsDamagedBackup()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    require(fixture.slots.create("healthy", "Healthy", state).succeeded(),
            "create healthy slot");
    const auto result = fixture.slots.backupDamagedSlot("healthy");
    require(!result.succeeded(), "readable slot is not backed up as damaged");
    require(!std::filesystem::exists(directory.path() / "healthy.sav.corrupt.bak"),
            "healthy slot does not produce a recovery backup");
    require(fixture.slots.exists("healthy"), "healthy original slot remains available");
}

void testRestoreFromValidatedBackupRequiresConfirmationAndPreservesDamagedOriginal()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());

    GameState expected;
    expected.world.currentLocationId = "recovered-location";
    require(fixture.slots.create("known_good", "Known good", expected).succeeded(),
            "create valid recovery source");

    const auto target = directory.path() / "broken_target.sav";
    const auto preserved = std::filesystem::path(target.string() + ".pre-restore.bak");
    const std::string damaged = "{damaged original bytes";
    {
        std::ofstream output(target, std::ios::binary);
        output.write(damaged.data(), static_cast<std::streamsize>(damaged.size()));
    }

    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };

    const auto unconfirmed = fixture.slots.restoreSlotFromBackup(
        "broken_target", directory.path() / "known_good.sav");
    require(!unconfirmed.succeeded(),
            "replacing an existing damaged slot requires explicit confirmation");
    require(readBytes(target) == damaged,
            "unconfirmed restore leaves damaged original unchanged");
    require(!std::filesystem::exists(preserved),
            "unconfirmed restore does not create preservation copy");

    const auto restored = fixture.slots.restoreSlotFromBackup(
        "broken_target", directory.path() / "known_good.sav", true);
    require(restored.succeeded(), "confirmed restore from valid backup succeeds");
    require(readBytes(preserved) == damaged,
            "confirmed restore preserves exact damaged original bytes");
    require(readBytes(directory.path() / "known_good.sav")
                == readBytes(target),
            "restore copies the exact validated backup document");

    GameState loaded;
    require(fixture.slots.load("broken_target", loaded).succeeded(),
            "restored slot is loadable");
    require(loaded.world.currentLocationId == "recovered-location",
            "restored slot contains backup game state");
}

void testRestoreRejectsInvalidBackupAndHealthyDestination()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());

    const auto target = directory.path() / "damaged.sav";
    const auto invalidBackup = directory.path() / "invalid-backup.sav";
    const std::string damaged = "{keep this damaged original";
    {
        std::ofstream output(target, std::ios::binary);
        output << damaged;
    }
    {
        std::ofstream output(invalidBackup, std::ios::binary);
        output << "not a valid save";
    }

    const auto invalid = fixture.slots.restoreSlotFromBackup(
        "damaged", invalidBackup, true);
    require(!invalid.succeeded(), "invalid backup is rejected");
    std::ifstream targetInput(target, std::ios::binary);
    const std::string afterInvalid{std::istreambuf_iterator<char>(targetInput),
                                   std::istreambuf_iterator<char>()};
    require(afterInvalid == damaged,
            "invalid backup cannot change damaged destination");
    require(!std::filesystem::exists(target.string() + ".pre-restore.bak"),
            "invalid backup does not trigger preservation or replacement");

    GameState state;
    state.world.currentLocationId = "healthy-target";
    require(fixture.slots.create("healthy_target", "Healthy", state).succeeded(),
            "create healthy destination");
    GameState recoveryState;
    recoveryState.world.currentLocationId = "valid-recovery-source";
    require(fixture.slots.create("valid_recovery", "Recovery source", recoveryState).succeeded(),
            "create valid source for healthy-destination rejection");
    const auto healthy = fixture.slots.restoreSlotFromBackup(
        "healthy_target", directory.path() / "valid_recovery.sav", true);
    require(!healthy.succeeded(),
            "recovery never replaces a healthy destination slot");
    GameState loaded;
    require(fixture.slots.load("healthy_target", loaded).succeeded(),
            "healthy destination remains loadable");
    require(loaded.world.currentLocationId == "healthy-target",
            "healthy destination state remains unchanged");
}

void testRestoreDoesNotOverwriteExistingPreRestoreBackup()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    state.world.currentLocationId = "backup-state";
    require(fixture.slots.create("restore_source", "Source", state).succeeded(),
            "create restore source");

    const auto target = directory.path() / "damaged_again.sav";
    const auto preserved = std::filesystem::path(target.string() + ".pre-restore.bak");
    const std::string damaged = "{original damaged bytes";
    const std::string sentinel = "existing protected preservation copy";
    { std::ofstream output(target, std::ios::binary); output << damaged; }
    { std::ofstream output(preserved, std::ios::binary); output << sentinel; }

    const auto result = fixture.slots.restoreSlotFromBackup(
        "damaged_again", directory.path() / "restore_source.sav", true);
    require(!result.succeeded(),
            "restore fails rather than overwriting an existing preservation backup");

    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    require(readBytes(target) == damaged,
            "failed restore leaves original damaged slot unchanged");
    require(readBytes(preserved) == sentinel,
            "existing preservation backup remains unchanged");
}

void testRestoreToMissingSlotAndReplacementFailureAreSafe()
{
    TemporaryDirectory directory;
    Fixture normal(directory.path());
    GameState expected;
    expected.world.currentLocationId = "newly-restored";
    require(normal.slots.create("restore_source", "Source", expected).succeeded(),
            "create source for missing destination restore");
    const auto missingRestore = normal.slots.restoreSlotFromBackup(
        "new_destination", directory.path() / "restore_source.sav");
    require(missingRestore.succeeded(),
            "valid backup can restore a missing slot without replacement confirmation");
    GameState loaded;
    require(normal.slots.load("new_destination", loaded).succeeded(),
            "newly restored slot loads");
    require(loaded.world.currentLocationId == "newly-restored",
            "newly restored slot has backup state");

    const auto damagedTarget = directory.path() / "write_failure_target.sav";
    const std::string damaged = "{preserve on write failure";
    { std::ofstream output(damagedTarget, std::ios::binary); output << damaged; }

    SaveFileStorageHooks hooks;
    hooks.replaceFile = [](const std::filesystem::path& temporary,
                           const std::filesystem::path& target) {
        // Allow the preservation backup to be atomically published; inject
        // failure only when replacing the damaged save itself.
        if (target.filename().string().ends_with(".pre-restore.bak"))
        {
#ifdef _WIN32
            if (MoveFileExW(temporary.c_str(), target.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                return SaveOperationResult{};
            return SaveOperationResult({SaveError{
                SaveErrorCode::FileWriteFailed, {}, target.string(),
                "Could not publish pre-restore backup."}});
#else
            std::error_code error;
            std::filesystem::rename(temporary, target, error);
            if (!error) return SaveOperationResult{};
            return SaveOperationResult({SaveError{
                SaveErrorCode::FileWriteFailed, {}, target.string(), error.message()}});
#endif
        }
        return SaveOperationResult({SaveError{
            SaveErrorCode::FileWriteFailed, {}, target.string(),
            "injected recovery replacement failure"}});
    };
    Fixture failing(directory.path(), std::move(hooks));
    const auto failed = failing.slots.restoreSlotFromBackup(
        "write_failure_target", directory.path() / "restore_source.sav", true);
    require(!failed.succeeded(), "injected restore replacement failure is reported");

    std::ifstream targetInput(damagedTarget, std::ios::binary);
    const std::string after{std::istreambuf_iterator<char>(targetInput),
                            std::istreambuf_iterator<char>()};
    require(after == damaged,
            "failed atomic replacement leaves damaged destination unchanged");
    std::ifstream preservedInput(damagedTarget.string() + ".pre-restore.bak",
                                 std::ios::binary);
    const std::string preserved{std::istreambuf_iterator<char>(preservedInput),
                                std::istreambuf_iterator<char>()};
    require(preserved == damaged,
            "failed restore retains exact pre-restoration copy");
}




void testPreservationCopyFileSyncFailureLeavesTargetAndAllowsRetry()
{
    TemporaryDirectory directory;
    const auto root = directory.path();
    Fixture normal(root);
    GameState recovery;
    recovery.world.currentLocationId = "preservation-sync-recovery";
    require(normal.slots.create("pres_sync_source", "Source", recovery).succeeded(),
            "create source for preservation sync failure");

    const auto target = root / "pres_sync_target.sav";
    const auto preserved = std::filesystem::path(target.string() + ".pre-restore.bak");
    const std::string damaged = "{damaged before preservation sync failure";
    { std::ofstream output(target, std::ios::binary); output << damaged; }

    SaveFileStorageHooks hooks;
    hooks.syncFile = [preserved](const std::filesystem::path& temporary) {
        if (temporary.string().rfind(preserved.string() + ".tmp-", 0) == 0)
            return SaveOperationResult({SaveError{
                SaveErrorCode::FileDurabilityFailed, {}, temporary.string(),
                "injected preservation file-sync failure"}});
        return SaveOperationResult{};
    };
    Fixture failing(root, std::move(hooks));
    const auto failed = failing.slots.restoreSlotFromBackup(
        "pres_sync_target", root / "pres_sync_source.sav", true);
    require(!failed.succeeded(), "preservation file-sync failure is reported");

    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    require(readBytes(target) == damaged,
            "preservation file-sync failure leaves damaged target unchanged");
    require(!std::filesystem::exists(preserved),
            "failed preservation file sync does not publish final backup");

    const auto retry = normal.slots.restoreSlotFromBackup(
        "pres_sync_target", root / "pres_sync_source.sav", true);
    require(retry.succeeded(), "restore can be retried after preservation file-sync failure");
    require(readBytes(preserved) == damaged,
            "retry creates exact preservation copy");
}

void testPreservationCopyReplaceFailureLeavesTargetAndAllowsRetry()
{
    TemporaryDirectory directory;
    const auto root = directory.path();
    Fixture normal(root);
    GameState recovery;
    recovery.world.currentLocationId = "preservation-replace-recovery";
    require(normal.slots.create("pres_replace_source", "Source", recovery).succeeded(),
            "create source for preservation replace failure");

    const auto target = root / "pres_replace_target.sav";
    const auto preserved = std::filesystem::path(target.string() + ".pre-restore.bak");
    const std::string damaged = "{damaged before preservation replacement failure";
    { std::ofstream output(target, std::ios::binary); output << damaged; }

    SaveFileStorageHooks hooks;
    hooks.replaceFile = [preserved](
        const std::filesystem::path& temporary,
        const std::filesystem::path& destination) {
        if (destination == preserved)
            return SaveOperationResult({SaveError{
                SaveErrorCode::FileWriteFailed, {}, destination.string(),
                "injected preservation atomic-replace failure"}});
#ifdef _WIN32
        if (MoveFileExW(temporary.c_str(), destination.c_str(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return SaveOperationResult{};
        return SaveOperationResult({SaveError{
            SaveErrorCode::FileWriteFailed, {}, destination.string(),
            "could not replace destination"}});
#else
        std::error_code error;
        std::filesystem::rename(temporary, destination, error);
        if (!error) return SaveOperationResult{};
        return SaveOperationResult({SaveError{
            SaveErrorCode::FileWriteFailed, {}, destination.string(), error.message()}});
#endif
    };
    Fixture failing(root, std::move(hooks));
    const auto failed = failing.slots.restoreSlotFromBackup(
        "pres_replace_target", root / "pres_replace_source.sav", true);
    require(!failed.succeeded(), "preservation replacement failure is reported");

    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    require(readBytes(target) == damaged,
            "preservation replacement failure leaves damaged target unchanged");
    require(!std::filesystem::exists(preserved),
            "failed preservation replacement does not publish final backup");

    const auto retry = normal.slots.restoreSlotFromBackup(
        "pres_replace_target", root / "pres_replace_source.sav", true);
    require(retry.succeeded(), "restore can be retried after preservation replacement failure");
    require(readBytes(preserved) == damaged,
            "retry publishes exact preservation copy");
}

void testPreservationCopyDirectorySyncFailureRetainsBackupAndAllowsRetry()
{
    TemporaryDirectory directory;
    const auto root = directory.path();
    Fixture normal(root);
    GameState recovery;
    recovery.world.currentLocationId = "preservation-directory-recovery";
    require(normal.slots.create("pres_dir_source", "Source", recovery).succeeded(),
            "create source for preservation directory-sync failure");

    const auto target = root / "pres_dir_target.sav";
    const auto preserved = std::filesystem::path(target.string() + ".pre-restore.bak");
    const std::string damaged = "{damaged before preservation directory sync failure";
    { std::ofstream output(target, std::ios::binary); output << damaged; }

    auto syncCount = std::make_shared<std::atomic_int>(0);
    SaveFileStorageHooks hooks;
    hooks.syncDirectory = [syncCount](const std::filesystem::path& path) {
        if (syncCount->fetch_add(1) == 0)
            return SaveOperationResult({SaveError{
                SaveErrorCode::FileDurabilityFailed, {}, path.string(),
                "injected preservation directory-sync failure"}});
        return SaveOperationResult{};
    };
    Fixture failing(root, std::move(hooks));
    const auto failed = failing.slots.restoreSlotFromBackup(
        "pres_dir_target", root / "pres_dir_source.sav", true);
    require(!failed.succeeded(),
            "preservation directory-sync failure is reported");
    require(syncCount->load() == 1,
            "restore stops after preservation directory-sync failure");

    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    require(readBytes(target) == damaged,
            "preservation directory-sync failure leaves damaged target unchanged");
    require(readBytes(preserved) == damaged,
            "published preservation copy remains byte-identical after sync failure");

    const auto retry = normal.slots.restoreSlotFromBackup(
        "pres_dir_target", root / "pres_dir_source.sav", true);
    require(retry.succeeded(),
            "restore can retry using identical preservation copy after directory-sync failure");
    require(readBytes(preserved) == damaged,
            "retry never overwrites preservation copy");
}

void testRestoreRejectsSymlinkRecoverySourceAndDestination()
{
    TemporaryDirectory directory;
    const auto root = directory.path();
    Fixture fixture(root);
    GameState sourceState;
    sourceState.world.currentLocationId = "symlink-source-state";
    require(fixture.slots.create("real_source", "Real source", sourceState).succeeded(),
            "create real recovery source");

    const auto sourceLink = root / "source-link.sav";
    std::error_code linkError;
    std::filesystem::create_symlink(root / "real_source.sav", sourceLink, linkError);
    if (!linkError)
    {
        const auto rejected = fixture.slots.restoreSlotFromBackup(
            "missing_from_symlink", sourceLink);
        require(!rejected.succeeded(),
                "recovery rejects a symlink as its source");
        require(rejected.errors().front().code == SaveErrorCode::InvalidArgument,
                "symlink recovery source reports InvalidArgument");
        require(!fixture.slots.exists("missing_from_symlink"),
                "rejected symlink source does not create destination");
    }

    const auto externalTarget = root / "external-target.sav";
    const std::string externalBytes = "{external file must not be replaced";
    { std::ofstream output(externalTarget, std::ios::binary); output << externalBytes; }
    const auto destinationLink = root / "linked_destination.sav";
    linkError.clear();
    std::filesystem::create_symlink(externalTarget, destinationLink, linkError);
    if (!linkError)
    {
        const auto rejected = fixture.slots.restoreSlotFromBackup(
            "linked_destination", root / "real_source.sav", true);
        require(!rejected.succeeded(),
                "recovery rejects a symlink destination");
        std::ifstream input(externalTarget, std::ios::binary);
        const std::string after{std::istreambuf_iterator<char>(input),
                                std::istreambuf_iterator<char>()};
        require(after == externalBytes,
                "rejected symlink destination leaves external target unchanged");
        require(!std::filesystem::exists(
                    destinationLink.string() + ".pre-restore.bak"),
                "rejected symlink destination creates no preservation copy");
    }
}

void testRestoreFileSyncFailurePreservesDamagedSlotAndBackup()
{
    TemporaryDirectory directory;
    const auto sourceDir = directory.path();
    Fixture normal(sourceDir);
    GameState recovery;
    recovery.world.currentLocationId = "sync-recovery";
    require(normal.slots.create("sync_source", "Sync source", recovery).succeeded(),
            "create source for restore file-sync failure");

    const auto target = sourceDir / "sync_target.sav";
    const auto preserved = std::filesystem::path(target.string() + ".pre-restore.bak");
    const std::string damaged = "{damaged before file-sync failure";
    { std::ofstream output(target, std::ios::binary); output << damaged; }

    SaveFileStorageHooks hooks;
    hooks.syncFile = [target](const std::filesystem::path& temporary) {
        if (temporary.string().rfind(target.string() + ".tmp-", 0) == 0)
            return SaveOperationResult({SaveError{
                SaveErrorCode::FileDurabilityFailed, {}, temporary.string(),
                "injected restored-file synchronization failure"}});
        return SaveOperationResult{};
    };
    Fixture failing(sourceDir, std::move(hooks));
    const auto result = failing.slots.restoreSlotFromBackup(
        "sync_target", sourceDir / "sync_source.sav", true);
    require(!result.succeeded(), "restore reports restored-file sync failure");
    require(result.errors().front().code == SaveErrorCode::FileDurabilityFailed,
            "restored-file sync failure has FileDurabilityFailed");

    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    require(readBytes(target) == damaged,
            "file-sync failure leaves damaged destination byte-identical");
    require(readBytes(preserved) == damaged,
            "file-sync failure retains exact pre-restore backup");
    GameState stillDamaged;
    require(!normal.slots.load("sync_target", stillDamaged).succeeded(),
            "file-sync failure does not publish an invalid replacement");
}

void testRestoreAtomicReplaceFailurePreservesDamagedSlotAndBackup()
{
    TemporaryDirectory directory;
    const auto sourceDir = directory.path();
    Fixture normal(sourceDir);
    GameState recovery;
    recovery.world.currentLocationId = "replace-recovery";
    require(normal.slots.create("replace_source", "Replace source", recovery).succeeded(),
            "create source for restore replacement failure");

    const auto target = sourceDir / "replace_target.sav";
    const auto preserved = std::filesystem::path(target.string() + ".pre-restore.bak");
    const std::string damaged = "{damaged before replacement failure";
    { std::ofstream output(target, std::ios::binary); output << damaged; }

    SaveFileStorageHooks hooks;
    hooks.replaceFile = [target](
        const std::filesystem::path& temporary,
        const std::filesystem::path& destination) {
        if (destination == target)
            return SaveOperationResult({SaveError{
                SaveErrorCode::FileWriteFailed, {}, destination.string(),
                "injected restored-slot replacement failure"}});
#ifdef _WIN32
        if (MoveFileExW(temporary.c_str(), destination.c_str(),
                MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return SaveOperationResult{};
        return SaveOperationResult({SaveError{
            SaveErrorCode::FileWriteFailed, {}, destination.string(),
            "could not publish pre-restore backup"}});
#else
        std::error_code error;
        std::filesystem::rename(temporary, destination, error);
        if (!error) return SaveOperationResult{};
        return SaveOperationResult({SaveError{
            SaveErrorCode::FileWriteFailed, {}, destination.string(), error.message()}});
#endif
    };
    Fixture failing(sourceDir, std::move(hooks));
    const auto result = failing.slots.restoreSlotFromBackup(
        "replace_target", sourceDir / "replace_source.sav", true);
    require(!result.succeeded(), "restore reports atomic replacement failure");
    require(result.errors().front().code == SaveErrorCode::FileWriteFailed,
            "replacement failure has FileWriteFailed");

    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    require(readBytes(target) == damaged,
            "replacement failure leaves damaged destination byte-identical");
    require(readBytes(preserved) == damaged,
            "replacement failure retains exact pre-restore backup");
    GameState stillDamaged;
    require(!normal.slots.load("replace_target", stillDamaged).succeeded(),
            "replacement failure leaves destination unreadable rather than partial");
}

void testRestoreDirectorySyncFailureReportsVisibleCompleteReplacement()
{
    TemporaryDirectory directory;
    const auto sourceDir = directory.path();
    Fixture normal(sourceDir);
    GameState recovery;
    recovery.world.currentLocationId = "directory-sync-recovery";
    require(normal.slots.create("directory_source", "Directory source", recovery).succeeded(),
            "create source for restore directory-sync failure");

    const auto target = sourceDir / "directory_target.sav";
    const auto preserved = std::filesystem::path(target.string() + ".pre-restore.bak");
    const std::string damaged = "{damaged before directory-sync failure";
    { std::ofstream output(target, std::ios::binary); output << damaged; }

    auto directorySyncCount = std::make_shared<std::atomic_int>(0);
    SaveFileStorageHooks hooks;
    hooks.syncDirectory = [directorySyncCount](const std::filesystem::path& path) {
        const int call = directorySyncCount->fetch_add(1) + 1;
        if (call == 2)
            return SaveOperationResult({SaveError{
                SaveErrorCode::FileDurabilityFailed, {}, path.string(),
                "injected destination directory synchronization failure"}});
        return SaveOperationResult{};
    };
    Fixture failing(sourceDir, std::move(hooks));
    const auto result = failing.slots.restoreSlotFromBackup(
        "directory_target", sourceDir / "directory_source.sav", true);
    require(!result.succeeded(),
            "restore reports directory-sync failure after replacement");
    require(result.errors().front().code == SaveErrorCode::FileDurabilityFailed,
            "directory-sync failure has FileDurabilityFailed");
    require(directorySyncCount->load() == 2,
            "preservation and restored destination each reach directory sync");

    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    require(readBytes(preserved) == damaged,
            "directory-sync failure leaves pre-restore backup unchanged");
    require(readBytes(target) == readBytes(sourceDir / "directory_source.sav"),
            "directory-sync failure leaves complete replacement visible");

    GameState restored;
    require(normal.slots.load("directory_target", restored).succeeded(),
            "replacement remains loadable after directory-sync failure");
    require(restored.world.currentLocationId == "directory-sync-recovery",
            "visible replacement contains complete recovery state");
    const auto retry = normal.slots.restoreSlotFromBackup(
        "directory_target", sourceDir / "directory_source.sav", true);
    require(!retry.succeeded(),
            "retry does not replace a healthy slot after post-replacement sync failure");
    require(readBytes(preserved) == damaged,
            "retry cannot alter the preserved damaged original");
}

void testRemoveSlot()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    require(fixture.slots.save("remove_me", state).succeeded(), "save before remove");
    require(fixture.slots.remove("remove_me").succeeded(), "remove existing slot");
    require(!fixture.slots.exists("remove_me"), "removed slot no longer exists");
    const auto missing = fixture.slots.remove("remove_me");
    require(!missing.succeeded(), "removing missing slot fails");
    require(missing.errors().front().code == SaveErrorCode::SaveSlotNotFound, "missing slot has explicit error code");
}

void testInvalidSlotLoadAndRemove()
{
    TemporaryDirectory directory;
    Fixture fixture(directory.path());
    GameState state;
    const auto load = fixture.slots.load("../escape", state);
    const auto remove = fixture.slots.remove("../escape");
    require(!load.succeeded() && !remove.succeeded(), "load and remove reject invalid IDs");
    require(load.errors().front().code == SaveErrorCode::InvalidArgument
            && remove.errors().front().code == SaveErrorCode::InvalidArgument, "invalid IDs report InvalidArgument");
}
}

int main(int argc, char* argv[])
{
    if (argc > 1 && (std::string_view(argv[1]) == "--slot-crash-before"
                     || std::string_view(argv[1]) == "--slot-crash-after"
                     || std::string_view(argv[1]) == "--restore-crash-before"
                     || std::string_view(argv[1]) == "--restore-crash-after"
                     || std::string_view(argv[1]) == "--restore-backup-create-crash"
                     || std::string_view(argv[1]) == "--restore-lock-hold"
                     || std::string_view(argv[1]) == "--restore-lock-contender"
                     || std::string_view(argv[1]) == "--restore-load-contender"
                     || std::string_view(argv[1]) == "--restore-metadata-contender"
                     || std::string_view(argv[1]) == "--restore-list-contender"
                     || std::string_view(argv[1]) == "--restore-info-contender"
                      || std::string_view(argv[1]) == "--restore-diagnose-contender"
                      || std::string_view(argv[1]) == "--race-save"
                      || std::string_view(argv[1]) == "--race-remove"
                      || std::string_view(argv[1]) == "--race-rename"
                      || std::string_view(argv[1]) == "--race-rename-a"
                      || std::string_view(argv[1]) == "--race-rename-b"))
        return runSlotCrashChild(argc, argv);
#ifdef _WIN32
    std::wstring executable(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, executable.data(),
                                            static_cast<DWORD>(executable.size()));
    if (length == 0 || length >= executable.size()) return 120;
    executable.resize(length);
    testExecutablePath = std::filesystem::path(executable);
#else
    std::error_code executableError;
    testExecutablePath = std::filesystem::absolute(argv[0], executableError);
    if (executableError) testExecutablePath = argv[0];
#endif
    testSlotCrashBeforeReplacementPreservesOldDocument();
    testSlotCrashAfterReplacementKeepsNewDocument();
    testRestoreCrashDuringPreservationCopyCanBeRetried();
    testConcurrentRestoreOperationsAreSerializedAcrossProcesses();
    testConcurrentSaveAndRemoveAreSerializedAcrossProcesses();
    testConcurrentRenameAndRemoveAreSerializedAcrossProcesses();
    testConcurrentRenameAndSaveAreSerializedAcrossProcesses();
    testConcurrentRenamesAreSerializedAcrossProcesses();
    testSlotReadWaitsForConcurrentRestoreAcrossProcesses();
    testSlotDiagnosticWaitsForConcurrentRestoreAcrossProcesses();
    testSlotMetadataReadWaitsForConcurrentRestoreAcrossProcesses();
    testSlotListingWaitsForConcurrentRestoreAcrossProcesses();
    testSlotInfoWaitsForConcurrentRestoreAcrossProcesses();
    testRestoreCrashBeforeReplacementCanBeRetried();
    testRestoreCrashAfterReplacementIsComplete();
    testSaveLoadAndOverwriteMetadata();
    testRenamePreservesSaveDates();
    testLegacySaveIsListedAndCanBeRenamed();
    testLegacyScenarioSlotLoadsAndUpgradesOnSave();
    testCreateWithTitleAndDuplicateRejection();
    testGetInfoForMissingSlotDoesNotMutateOutput();
    testLegacyAndInvalidMetadataStatuses();
    testSortOrders();
    testSlotIdValidationAndPathTraversalRejection();
    testExistsAndSortedList();
    testListIgnoresUnrelatedFiles();
    testMissingDirectoryListsAsEmpty();
    testCorruptSlotDoesNotChangeLiveState();
    testWriteFailureDoesNotReportSuccessfulSave();
    testSlotMetadataRemainsConsistentWhenSaveReplacementFails();
    testSlotRenameFailurePreservesPreviousMetadata();
    testDiagnoseSlotReturnsStructuredErrorsWithoutChangingSourceOrLiveState();
    testDiagnoseHealthyAndMissingSlots();
    testDamagedSlotBackupPreservesOriginalAndNeverOverwrites();
    testHealthySlotCannotBeMarkedAsDamagedBackup();
    testRestoreFromValidatedBackupRequiresConfirmationAndPreservesDamagedOriginal();
    testRestoreRejectsInvalidBackupAndHealthyDestination();
    testRestoreDoesNotOverwriteExistingPreRestoreBackup();
    testRestoreToMissingSlotAndReplacementFailureAreSafe();
    testPreservationCopyFileSyncFailureLeavesTargetAndAllowsRetry();
    testPreservationCopyReplaceFailureLeavesTargetAndAllowsRetry();
    testPreservationCopyDirectorySyncFailureRetainsBackupAndAllowsRetry();
    testRestoreRejectsSymlinkRecoverySourceAndDestination();
    testRestoreFileSyncFailurePreservesDamagedSlotAndBackup();
    testRestoreAtomicReplaceFailurePreservesDamagedSlotAndBackup();
    testRestoreDirectorySyncFailureReportsVisibleCompleteReplacement();
    testRemoveSlot();
    testInvalidSlotLoadAndRemove();
    std::cout << "All SaveSlotManager tests passed.\n";
    return 0;
}
