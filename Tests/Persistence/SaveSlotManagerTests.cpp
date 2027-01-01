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
#include <memory>
#include <string>
#include <utility>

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
    testRemoveSlot();
    testInvalidSlotLoadAndRemove();
    std::cout << "All SaveSlotManager tests passed.\n";
    return 0;
}
