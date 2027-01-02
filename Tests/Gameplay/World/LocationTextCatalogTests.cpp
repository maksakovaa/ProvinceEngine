#include "Engine/Gameplay/World/LocationTextCatalog.h"
#include "Engine/Gameplay/World/WorldService.h"
#include "Engine/Gameplay/Context/GameContext.h"
#include "Engine/Gameplay/Time/IGameTime.h"
#include "Engine/Gameplay/Characters/ICharacters.h"
#include "Engine/Gameplay/Characters/ICharacterManagement.h"
#include "Engine/Gameplay/Characters/ICharacterNeedsSystem.h"
#include "Engine/Gameplay/Characters/ICharacterRelationshipsSystem.h"
#include "Engine/Gameplay/Characters/ICharacterRestSystem.h"

#include <cstdlib>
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
        std::exit(EXIT_FAILURE);
    }
}

class FakeMediaLoader final : public IMediaLoader
{
public:
    MediaHandle request(std::string_view id, MediaType type) override
    {
        lastId = id;
        lastType = type;
        ++requests;
        return MediaHandle{static_cast<std::uint64_t>(requests)};
    }
    MediaLoadState state(MediaHandle) const noexcept override
    {
        return MediaLoadState::Queued;
    }
    void release(MediaHandle) noexcept override { ++releases; }

    std::string lastId;
    MediaType lastType = MediaType::Image;
    int requests = 0;
    int releases = 0;
};

class TestLocation final : public Location
{
public:
    explicit TestLocation(std::string value) : m_id(std::move(value)) {}
    std::string_view id() const noexcept override { return m_id; }
    LocationMediaLayout mediaLayout() const noexcept override
    {
        return m_id == "gallery" ? LocationMediaLayout::Vertical : LocationMediaLayout::Grid;
    }
    bool onEnter(GameContext& context) override
    {
        ++entries;
        if (m_id == "gallery")
        {
            requested = requestMedia(context, "gallery.intro", MediaType::Video);
            secondary = requestMedia(context, "gallery.detail", MediaType::Image);
        }
        return true;
    }
    void onExit(GameContext&) override { ++exits; }

    int entries = 0;
    int exits = 0;
    MediaHandle requested;
    MediaHandle secondary;

private:
    std::string m_id;
};

class FailingLocation final : public Location
{
public:
    std::string_view id() const noexcept override { return "broken"; }
    bool onEnter(GameContext& context) override
    {
        ++entries;
        requested = requestImage(context, "broken.background");
        return false;
    }
    void onExit(GameContext&) override { ++exits; }

    int entries = 0;
    int exits = 0;
    MediaHandle requested;
};

class FakeTime final : public IGameTime
{
public:
    int dayNumber() const noexcept override { return 1; }
    int minuteOfDay() const noexcept override { return 0; }
    bool advanceMinutes(int, CharacterData&) override { return true; }
};
class FakeCharacters final : public ICharacters
{
public:
    CharacterData* find(std::string_view) override { return nullptr; }
    const CharacterData* find(std::string_view) const override { return nullptr; }
    std::size_t size() const noexcept override { return 0; }
};
class FakeManagement final : public ICharacterManagement
{
public:
    bool registerCharacter(CharacterData) override { return false; }
    bool removeCharacter(std::string_view) override { return false; }
};
class FakeNeeds final : public ICharacterNeedsSystem
{
public:
    bool changeFood(std::string_view, int) override { return false; }
    bool changeWater(std::string_view, int) override { return false; }
    bool changeEnergy(std::string_view, int) override { return false; }
};
class FakeRelationships final : public ICharacterRelationshipsSystem
{
public:
    RelationshipValueResult getValue(std::string_view, std::string_view) const override { return {}; }
    bool hasValue(std::string_view, std::string_view) const override { return false; }
    RelationshipOperationResult setValue(std::string_view, std::string_view, int) override { return {}; }
    RelationshipOperationResult changeValue(std::string_view, std::string_view, int) override { return {}; }
    RelationshipOperationResult removeValue(std::string_view, std::string_view) override { return {}; }
};
class FakeRest final : public ICharacterRestSystem
{
public:
    bool sleep(CharacterData&, const SleepRequest&) override { return false; }
    bool wakeUp(CharacterData&, WakeUpMode) override { return false; }
};
}

int main()
{
    WorldState state;
    WorldService world(state);
    LocationRegistry registry;
    auto gallery = std::make_unique<TestLocation>("gallery");
    auto* galleryPtr = gallery.get();
    auto home = std::make_unique<TestLocation>("home");
    auto* homePtr = home.get();
    require(registry.add(std::move(gallery)), "register gallery location");
    require(registry.add(std::move(home)), "register home location");
    require(!registry.add(std::make_unique<TestLocation>("home")),
            "duplicate C++ location IDs are rejected");
    require(registry.size() == 2, "registry contains registered locations");

    LocationTextCatalog catalog;
    auto result = catalog.load(R"({
        "schemaVersion": 1,
        "locations": [
            {"id":"gallery","displayName":"Gallery",
             "description":"A quiet gallery."},
            {"id":"home","displayName":"Home"}
        ]
    })", registry);
    require(result.succeeded() && result.loadedCount == 2,
            "text catalog loads descriptions for registered locations");
    const auto* galleryText = catalog.find("gallery");
    require(galleryText && galleryText->displayName == "Gallery",
            "display name is available from text catalog");
    require(galleryText && galleryText->description == "A quiet gallery.",
            "description is available from text catalog");
    require(catalog.find("home") && catalog.find("home")->description.empty(),
            "description is optional");

    result = catalog.load(R"({"schemaVersion":1,"locations":[
        {"id":"missing","displayName":"Missing"}
    ]})", registry);
    require(result.status == LocationTextCatalogLoadStatus::InvalidDocument,
            "text for an unregistered C++ location is rejected");
    require(catalog.size() == 2 && catalog.find("gallery"),
            "failed text load leaves previous catalog intact");

    result = catalog.load(R"({"schemaVersion":1,"locations":[
        {"id":"gallery","displayName":"One"},
        {"id":"gallery","displayName":"Two"}
    ]})", registry);
    require(result.status == LocationTextCatalogLoadStatus::InvalidDocument,
            "duplicate text IDs are rejected");
    result = catalog.load("{", registry);
    require(result.status == LocationTextCatalogLoadStatus::InvalidJson,
            "invalid JSON is reported");
    result = catalog.load(R"({"schemaVersion":2,"locations":[]})", registry);
    require(result.status == LocationTextCatalogLoadStatus::InvalidDocument,
            "unsupported schema version is rejected");

    auto broken = std::make_unique<FailingLocation>();
    auto* brokenPtr = broken.get();
    require(registry.add(std::move(broken)),
            "register location whose entry can fail");

    FakeTime time;
    FakeCharacters characters;
    FakeManagement management;
    FakeNeeds needs;
    FakeRelationships relationships;
    FakeRest rest;
    FakeMediaLoader media;
    GameContext context(world, time, characters, management, needs, relationships, rest);
    context.setMediaLoader(&media);
    require(world.setLocationRuntime(&registry, &context),
            "world service accepts its location registry and context");

    require(world.setCurrentLocationId("gallery"),
            "registered location can be activated");
    require(galleryPtr->entries == 1, "location enter callback is invoked");
    require(media.requests == 2 && media.lastId == "gallery.detail"
                && media.lastType == MediaType::Image,
            "location requests multiple media resources by logical ID through GameContext");
    require(world.currentLocationMediaLayout() == LocationMediaLayout::Vertical,
            "active location supplies its explicit media presentation layout");
    require(world.currentLocationMedia().size() == 2
                && world.currentLocationMedia()[0] == galleryPtr->requested
                && world.currentLocationMedia()[1] == galleryPtr->secondary,
            "all requested location media are exposed in request order");
    require(world.currentLocationMedia().front() == galleryPtr->requested,
            "requested video is exposed for viewport presentation");
    require(!world.setCurrentLocationId("unknown"),
            "unknown C++ location cannot be activated");
    require(world.currentLocationId() == "gallery",
            "failed transition preserves current location");

    require(!world.setCurrentLocationId("broken"),
            "location that rejects entry does not become active");
    require(brokenPtr->entries == 1 && brokenPtr->exits == 1,
            "failed entry is cleaned up through the exit path");
    require(media.requests == 3 && media.releases == 1,
            "media acquired during failed entry is immediately released");
    require(world.currentLocationId() == "gallery"
                && world.currentLocationMedia().size() == 2
                && world.currentLocationMedia().front() == galleryPtr->requested,
            "failed entry leaves the previous location and its media intact");

    require(world.setCurrentLocationId("home"),
            "second registered location can be activated");
    require(galleryPtr->exits == 1 && media.releases == 3,
            "leaving a location releases its requested media");
    require(homePtr->entries == 1, "new location enter callback is invoked");
    require(world.currentLocationMedia().empty(),
            "location without media leaves viewport media empty");
    require(world.currentLocationMediaLayout() == LocationMediaLayout::Grid,
            "location without a custom layout uses the default grid layout");
    world.shutdown();
    require(homePtr->exits == 1, "shutdown exits the active location");

    std::cout << "All location registry, text catalog, and media lifecycle tests passed\n";
    return EXIT_SUCCESS;
}
