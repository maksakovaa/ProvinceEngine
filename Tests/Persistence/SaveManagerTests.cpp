#include "Engine/Persistence/SaveManager.h"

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
