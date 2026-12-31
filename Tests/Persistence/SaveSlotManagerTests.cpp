#include "Engine/Persistence/SaveSlotManager.h"
#include "Engine/Persistence/WorldSaveSerializer.h"
#include "Engine/Persistence/TimeSaveSerializer.h"
#include "Engine/Persistence/CharactersSaveSerializer.h"
#include "Engine/Persistence/CharacterRelationshipsSaveSerializer.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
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
    Fixture(const std::filesystem::path& directory)
        : system(manager, codec, storage)
        , slots(system, directory, "0.1.0")
    {
        require(manager.registerSerializer(std::make_unique<WorldSaveSerializer>()).succeeded(), "register world");
        require(manager.registerSerializer(std::make_unique<TimeSaveSerializer>()).succeeded(), "register time");
        require(manager.registerSerializer(std::make_unique<CharactersSaveSerializer>()).succeeded(), "register characters");
        require(manager.registerSerializer(std::make_unique<CharacterRelationshipsSaveSerializer>()).succeeded(), "register relationships");
        require(manager.finalizeRegistration().succeeded(), "finalize registry");
    }
    SaveManager manager;
    SaveDocumentCodec codec;
    SaveFileStorage storage;
    SaveSystem system;
    SaveSlotManager slots;
};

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

    const auto result = fixture.slots.list();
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

int main()
{
    testSaveLoadAndOverwriteMetadata();
    testRenamePreservesSaveDates();
    testLegacySaveIsListedAndCanBeRenamed();
    testSlotIdValidationAndPathTraversalRejection();
    testExistsAndSortedList();
    testListIgnoresUnrelatedFiles();
    testMissingDirectoryListsAsEmpty();
    testCorruptSlotDoesNotChangeLiveState();
    testWriteFailureDoesNotReportSuccessfulSave();
    testRemoveSlot();
    testInvalidSlotLoadAndRemove();
    std::cout << "All SaveSlotManager tests passed.\n";
    return 0;
}
