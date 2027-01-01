#include "Engine/Persistence/SaveManager.h"
#include "Engine/Persistence/ScenarioSaveSerializer.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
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

class WorldSerializer final : public ISaveSectionSerializer
{
public:
    std::string_view sectionId() const noexcept override { return "world"; }
    std::uint32_t schemaVersion() const noexcept override { return 1; }
    bool required() const noexcept override { return true; }

    bool serialize(const GameState& state, SaveValue& value, SaveError& error) const override
    {
        if (failSerialize)
        {
            error = {SaveErrorCode::SectionSerializationFailed, "world", {}, "test failure"};
            return false;
        }
        value = {{"currentLocationId", state.world.currentLocationId}};
        error = {};
        return true;
    }

    bool deserialize(const SaveValue& value, GameState& state, SaveError& error) const override
    {
        if (failDeserialize || !value.is_object()
            || !value.contains("currentLocationId")
            || !value.at("currentLocationId").is_string())
        {
            error = {SaveErrorCode::SectionDeserializationFailed, "world", {}, "invalid world"};
            return false;
        }
        state.world.currentLocationId = value.at("currentLocationId").get<std::string>();
        error = {};
        return true;
    }

    bool failSerialize = false;
    bool failDeserialize = false;
};

SaveManager makeManager()
{
    SaveManager manager;
    const auto result = manager.registerSerializer(std::make_unique<WorldSerializer>());
    require(result.succeeded(), "register world serializer");
    require(manager.registerSerializer(
                std::make_unique<ScenarioSaveSerializer>()).succeeded(),
            "register scenario serializer");
    return manager;
}

SaveValue worldDocument(std::string location = "home")
{
    return {
        {"formatVersion", 1},
        {"sections", {
            {"world", {
                {"required", true},
                {"schemaVersion", 1},
                {"data", {{"currentLocationId", std::move(location)}}}
            }}
        }}
    };
}

void testSerializeAndDeserializeRoundTrip()
{
    auto manager = makeManager();
    GameState source;
    source.world.currentLocationId = "home";

    SaveValue document;
    require(manager.serialize(source, document).succeeded(), "serialize succeeds");
    require(document.at("formatVersion").get<int>() == 1, "format version written");
    require(document.at("sections").at("world").at("required").get<bool>(),
            "required metadata written");
    require(document.at("sections").at("world").at("data")
                .at("currentLocationId").get<std::string>() == "home",
            "world payload written");

    GameState loaded;
    loaded.world.currentLocationId = "old";
    require(manager.deserialize(document, loaded).succeeded(), "deserialize succeeds");
    require(loaded.world.currentLocationId == "home", "world state restored");
}

void testVersionOneScenarioSectionMigratesThroughSaveManager()
{
    auto manager = makeManager();
    SaveValue legacyDocument = worldDocument("legacy-home");
    legacyDocument["sections"]["scenarios"] = {
        {"required", false},
        {"schemaVersion", 1},
        {"data", {
            {"globalVariables", SaveValue::object()},
            {"instances", SaveValue::array({
                {
                    {"instanceId", "legacy-instance"},
                    {"scenarioId", "intro"},
                    {"scenarioVersion", 1},
                    {"variables", SaveValue::object()},
                    {"frames", SaveValue::array({
                        {
                            {"scenarioId", "intro"},
                            {"scenarioVersion", 1},
                            {"fragmentId", "resume"},
                            {"returnPointId", ""},
                            {"arguments", SaveValue::object()},
                            {"locals", SaveValue::object()}
                        }
                    })},
                    {"waitState", {
                        {"kind", "continue"},
                        {"text", "A saved line from schema version one."},
                        {"resumePointId", "after_line"}
                    }}
                }
            })}
        }}
    };

    GameState restored;
    const auto loadResult = manager.deserialize(legacyDocument, restored);
    require(loadResult.succeeded(),
            "SaveManager loads a version-one scenario section");
    require(restored.world.currentLocationId == "legacy-home",
            "other save sections load alongside migrated scenarios");
    require(restored.scenarios.instances.size() == 1,
            "legacy scenario instance is restored");

    const auto& wait = std::get<ContinueWait>(
        restored.scenarios.instances.front().waitState);
    require(wait.lines.size() == 1,
            "legacy single text is migrated into a text sequence");
    require(wait.currentLine()->kind == ScenarioTextKind::Narration,
            "legacy text is migrated as narration");
    require(wait.currentLine()->text == "A saved line from schema version one.",
            "legacy text is preserved");
    require(wait.resumePointId == "after_line",
            "legacy continuation point is preserved");

    SaveValue upgradedDocument;
    require(manager.serialize(restored, upgradedDocument).succeeded(),
            "migrated state can be saved again");
    const auto& upgradedSection =
        upgradedDocument.at("sections").at("scenarios");
    require(upgradedSection.at("schemaVersion").get<std::uint32_t>() == 2,
            "resave writes the current scenario schema version");
    const auto& upgradedWait =
        upgradedSection.at("data").at("instances").at(0).at("waitState");
    require(upgradedWait.at("kind") == "text_sequence",
            "resave writes the current text-sequence representation");
}

void testLegacyDocumentFormatMigratesBeforeSectionDeserialization()
{
    auto manager = makeManager();
    require(manager.registerFormatMigration(
        0,
        [](SaveValue& document, SaveError& error)
        {
            if (!document.is_object() || !document.contains("world")
                || !document.at("world").is_object())
            {
                error = {SaveErrorCode::FormatMigrationFailed, {}, "world",
                         "Legacy root world payload is missing."};
                return false;
            }
            document["sections"] = {
                {"world", {
                    {"required", true},
                    {"schemaVersion", 1},
                    {"data", document.at("world")}
                }}
            };
            document.erase("world");
            error = {};
            return true;
        }).succeeded(), "register version-zero document migration");

    SaveValue legacyDocument = {
        {"formatVersion", 0},
        {"world", {{"currentLocationId", "legacy-root-world"}}}
    };
    GameState restored;
    const auto result = manager.deserialize(legacyDocument, restored);
    require(result.succeeded(), "legacy root document migrates and loads");
    require(restored.world.currentLocationId == "legacy-root-world",
            "migrated root payload reaches the world section serializer");

    SaveValue upgraded;
    require(manager.serialize(restored, upgraded).succeeded(),
            "migrated legacy document can be saved in current format");
    require(upgraded.at("formatVersion") == SaveManager::FormatVersion,
            "resave emits the current root document version");
}

void testMissingDocumentMigrationRejectsWithoutChangingState()
{
    auto manager = makeManager();
    GameState live;
    live.world.currentLocationId = "preserve";
    SaveValue legacyDocument = {
        {"formatVersion", 0},
        {"world", {{"currentLocationId", "legacy"}}}
    };
    const auto result = manager.deserialize(legacyDocument, live);
    require(!result.succeeded(), "missing document migration step rejected");
    require(result.errors().front().code == SaveErrorCode::UnsupportedFormatVersion,
            "missing migration reports unsupported format");
    require(live.world.currentLocationId == "preserve",
            "missing migration does not mutate live game state");
}

void testFailedRootMigrationDoesNotChangeLiveState()
{
    auto manager = makeManager();
    require(manager.registerFormatMigration(
        0, [](SaveValue& document, SaveError& error)
        {
            document["partial"] = true;
            error = {SaveErrorCode::FormatMigrationFailed, {}, "legacy", "broken legacy document"};
            return false;
        }).succeeded(), "register failing root migration");

    GameState live;
    live.world.currentLocationId = "preserve-live-state";
    SaveValue legacy = {{"formatVersion", 0}, {"legacy", true}};
    const auto result = manager.deserialize(legacy, live);
    require(!result.succeeded(), "failed root migration rejects load");
    require(result.errors().front().code == SaveErrorCode::FormatMigrationFailed,
            "root migration failure is reported");
    require(live.world.currentLocationId == "preserve-live-state",
            "failed root migration leaves live GameState unchanged");
}

void testFailedDeserializeDoesNotChangeLiveState()
{
    auto manager = makeManager();
    GameState live;
    live.world.currentLocationId = "keep-me";

    SaveValue document = worldDocument();
    document["sections"]["world"]["data"] = 42;

    const auto result = manager.deserialize(document, live);
    require(!result.succeeded(), "malformed section rejected");
    require(live.world.currentLocationId == "keep-me",
            "live state unchanged after section failure");
}

void testUnknownOptionalSectionIsPreserved()
{
    auto manager = makeManager();
    SaveValue document = worldDocument();
    document["sections"]["future"] = SaveValue{
        {"required", false},
        {"schemaVersion", 3},
        {"data", SaveValue{{"opaque", SaveValue::array({1, 2, 3})}}}
    };

    GameState loaded;
    require(manager.deserialize(document, loaded).succeeded(),
            "unknown optional section accepted");

    SaveValue resaved;
    require(manager.serialize(loaded, resaved).succeeded(), "reserialize succeeds");
    require(resaved.at("sections").contains("future"),
            "unknown optional section retained");
    require(resaved.at("sections").at("future") == document.at("sections").at("future"),
            "unknown optional section preserved exactly");
}

void testUnknownRequiredSectionRejectedAtomically()
{
    auto manager = makeManager();
    GameState live;
    live.world.currentLocationId = "keep-me";
    SaveValue document = worldDocument();
    document["sections"]["future"] = {
        {"required", true}, {"schemaVersion", 1}, {"data", SaveValue::object()}
    };

    const auto result = manager.deserialize(document, live);
    require(!result.succeeded(), "unknown required section rejected");
    require(result.errors().front().code == SaveErrorCode::UnknownRequiredSection,
            "unknown required error reported");
    require(live.world.currentLocationId == "keep-me", "live state unchanged");
}

void testMissingRequiredSectionRejected()
{
    auto manager = makeManager();
    GameState live;
    SaveValue document = {
        {"formatVersion", 1},
        {"sections", SaveValue::object()}
    };
    const auto result = manager.deserialize(document, live);
    require(!result.succeeded(), "missing required section rejected");
    require(result.errors().front().code == SaveErrorCode::MissingRequiredSection,
            "missing required error reported");
}

void testUnsupportedVersionsRejected()
{
    auto manager = makeManager();
    GameState live;
    SaveValue document = worldDocument();
    document["formatVersion"] = 99;
    auto result = manager.deserialize(document, live);
    require(!result.succeeded()
                && result.errors().front().code == SaveErrorCode::UnsupportedFormatVersion,
            "unsupported format version rejected");

    document = worldDocument();
    document["sections"]["world"]["schemaVersion"] = 2;
    result = manager.deserialize(document, live);
    require(!result.succeeded()
                && result.errors().front().code == SaveErrorCode::UnsupportedSectionVersion,
            "unsupported section version rejected");
}

void testFinalizedRegistryRejectsFurtherRegistration()
{
    SaveManager manager;
    require(manager.registerSerializer(
                std::make_unique<WorldSerializer>()).succeeded(),
            "serializer registered before finalization");
    require(manager.finalizeRegistration().succeeded(),
            "registry finalization succeeds");
    require(manager.registrationFinalized(),
            "registry reports finalized");

    const auto result = manager.registerSerializer(
        std::make_unique<WorldSerializer>());
    require(!result.succeeded(),
            "registration after finalization rejected");
    require(result.errors().front().code == SaveErrorCode::InvalidArgument,
            "finalized registry error reported");
    require(!manager.finalizeRegistration().succeeded(),
            "registry cannot be finalized twice");
}

void testDuplicateSerializerRejected()
{
    SaveManager manager;
    require(manager.registerSerializer(std::make_unique<WorldSerializer>()).succeeded(),
            "first serializer registered");
    const auto result = manager.registerSerializer(std::make_unique<WorldSerializer>());
    require(!result.succeeded(), "duplicate serializer rejected");
    require(result.errors().front().code == SaveErrorCode::DuplicateSectionSerializer,
            "duplicate error reported");
}

void testInvalidGameStateCannotBeSerialized()
{
    auto manager = makeManager();
    GameState invalid;
    invalid.time.dayNumber = 0;
    SaveValue output = {{"sentinel", true}};

    const auto result = manager.serialize(invalid, output);
    require(!result.succeeded(), "invalid game state rejected");
    require(result.errors().front().code == SaveErrorCode::IntegrityValidationFailed,
            "integrity error reported");
    require(output.contains("sentinel"), "output unchanged on failure");
}
}

int main()
{
    testSerializeAndDeserializeRoundTrip();
    testVersionOneScenarioSectionMigratesThroughSaveManager();
    testLegacyDocumentFormatMigratesBeforeSectionDeserialization();
    testMissingDocumentMigrationRejectsWithoutChangingState();
    testFailedRootMigrationDoesNotChangeLiveState();
    testFailedDeserializeDoesNotChangeLiveState();
    testUnknownOptionalSectionIsPreserved();
    testUnknownRequiredSectionRejectedAtomically();
    testMissingRequiredSectionRejected();
    testUnsupportedVersionsRejected();
    testDuplicateSerializerRejected();
    testFinalizedRegistryRejectsFurtherRegistration();
    testInvalidGameStateCannotBeSerialized();

    std::cout << "All SaveManager tests passed.\n";
    return 0;
}
