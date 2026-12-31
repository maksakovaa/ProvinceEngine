#include "Engine/Persistence/SaveSystem.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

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
            / ("province-engine-save-system-"
               + std::to_string(timestamp) + "-"
               + std::to_string(counter.fetch_add(1)));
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

class WorldSerializer final : public ISaveSectionSerializer
{
public:
    std::string_view sectionId() const noexcept override { return "world"; }
    std::uint32_t schemaVersion() const noexcept override { return 1; }
    bool required() const noexcept override { return true; }

    bool serialize(const GameState& state, SaveValue& value, SaveError& error) const override
    {
        value = {{"currentLocationId", state.world.currentLocationId}};
        error = {};
        return true;
    }

    bool deserialize(const SaveValue& value, GameState& state, SaveError& error) const override
    {
        if (!value.is_object() || !value.contains("currentLocationId")
            || !value.at("currentLocationId").is_string())
        {
            error = {SaveErrorCode::SectionDeserializationFailed, "world", {},
                     "Invalid world section"};
            return false;
        }

        state.world.currentLocationId =
            value.at("currentLocationId").get<std::string>();
        error = {};
        return true;
    }
};

class Fixture final
{
public:
    Fixture()
        : system(manager, codec, storage)
    {
        require(manager.registerSerializer(
                    std::make_unique<WorldSerializer>()).succeeded(),
                "register world serializer");
    }

    SaveManager manager;
    SaveDocumentCodec codec;
    SaveFileStorage storage;
    SaveSystem system;
};

void testSaveAndLoadRoundTrip()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "slot1.sav";

    GameState source;
    source.world.currentLocationId = "beach";
    source.time.dayNumber = 12;
    source.time.minuteOfDay = 735;

    require(fixture.system.save(path, source).succeeded(),
            "save pipeline succeeds");

    GameState loaded;
    loaded.world.currentLocationId = "old";
    require(fixture.system.load(path, loaded).succeeded(),
            "load pipeline succeeds");
    require(loaded.world.currentLocationId == "beach",
            "world data restored");
    require(loaded.time.dayNumber == 12 && loaded.time.minuteOfDay == 735,
            "time data remains consistent with registered serializers/defaults");
}

void testMissingFilePreservesLiveState()
{
    TemporaryDirectory directory;
    Fixture fixture;
    GameState live;
    live.world.currentLocationId = "keep";

    const auto result = fixture.system.load(
        directory.path() / "missing.sav", live);
    require(!result.succeeded(), "missing save fails to load");
    require(result.errors().front().code == SaveErrorCode::FileReadFailed,
            "file read error propagated");
    require(live.world.currentLocationId == "keep",
            "live state unchanged after read failure");
}

void testMalformedJsonPreservesLiveState()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "broken.sav";

    {
        std::ofstream output(path, std::ios::binary);
        output << "{ invalid json";
    }

    GameState live;
    live.world.currentLocationId = "keep";
    const auto result = fixture.system.load(path, live);

    require(!result.succeeded(), "malformed JSON rejected");
    require(result.errors().front().code == SaveErrorCode::JsonParseFailed,
            "JSON parse error propagated");
    require(live.world.currentLocationId == "keep",
            "live state unchanged after parse failure");
}

void testInvalidStateDoesNotOverwriteExistingSave()
{
    TemporaryDirectory directory;
    Fixture fixture;
    const auto path = directory.path() / "slot.sav";

    GameState valid;
    valid.world.currentLocationId = "original";
    require(fixture.system.save(path, valid).succeeded(),
            "initial save succeeds");

    GameState invalid;
    invalid.time.dayNumber = 0;
    const auto result = fixture.system.save(path, invalid);

    require(!result.succeeded(), "invalid state cannot be saved");
    require(result.errors().front().code == SaveErrorCode::IntegrityValidationFailed,
            "integrity error propagated");

    GameState loaded;
    require(fixture.system.load(path, loaded).succeeded(),
            "previous save remains readable");
    require(loaded.world.currentLocationId == "original",
            "previous save was not overwritten");
}
}

int main()
{
    testSaveAndLoadRoundTrip();
    testMissingFilePreservesLiveState();
    testMalformedJsonPreservesLiveState();
    testInvalidStateDoesNotOverwriteExistingSave();

    std::cout << "All SaveSystem tests passed.\n";
    return 0;
}
