#include "Engine/Persistence/ISaveSectionSerializer.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <string_view>
#include <type_traits>

namespace
{
class TestWorldSerializer final : public ISaveSectionSerializer
{
public:
    std::string_view sectionId() const noexcept override
    {
        return "world";
    }

    std::uint32_t schemaVersion() const noexcept override
    {
        return 1;
    }

    bool required() const noexcept override
    {
        return true;
    }

    bool serialize(
        const GameState& state,
        SaveValue& value,
        SaveError& error) const override
    {
        value = {
            {"currentLocationId", state.world.currentLocationId}
        };
        error = {};
        return true;
    }

    bool deserialize(
        const SaveValue& value,
        GameState& state,
        SaveError& error) const override
    {
        if (!value.is_object() || !value.contains("currentLocationId")
            || !value.at("currentLocationId").is_string())
        {
            error = {
                SaveErrorCode::SectionDeserializationFailed,
                "world",
                "world.currentLocationId",
                "Expected a string"
            };
            return false;
        }

        state.world.currentLocationId =
            value.at("currentLocationId").get<std::string>();
        error = {};
        return true;
    }
};

void require(bool condition)
{
    if (!condition)
        std::abort();
}

void testSerializerMetadata()
{
    const TestWorldSerializer serializer;

    require(serializer.sectionId() == "world");
    require(serializer.schemaVersion() == 1);
    require(serializer.required());
}

void testSerializerRoundTrip()
{
    const TestWorldSerializer serializer;

    GameState source;
    source.world.currentLocationId = "home";

    SaveValue value;
    SaveError error;

    require(serializer.serialize(source, value, error));
    require(error.code == SaveErrorCode::None);
    require(value.is_object());
    require(value.at("currentLocationId").get<std::string>() == "home");

    GameState restored;
    restored.world.currentLocationId = "temporary";

    require(serializer.deserialize(value, restored, error));
    require(restored.world.currentLocationId == "home");
    require(error.code == SaveErrorCode::None);
}

void testDeserializeFailureDoesNotChangeOwnedSection()
{
    const TestWorldSerializer serializer;

    GameState state;
    state.world.currentLocationId = "unchanged";

    SaveValue invalid = {
        {"currentLocationId", 42}
    };
    SaveError error;

    require(!serializer.deserialize(invalid, state, error));
    require(state.world.currentLocationId == "unchanged");
    require(error.code == SaveErrorCode::SectionDeserializationFailed);
    require(error.sectionId == "world");
}

void testDifferentSectionRemainsUntouched()
{
    const TestWorldSerializer serializer;

    GameState state;
    state.world.currentLocationId = "before";
    state.time.dayNumber = 12;

    SaveValue value = {
        {"currentLocationId", "after"}
    };
    SaveError error;

    require(serializer.deserialize(value, state, error));
    require(state.world.currentLocationId == "after");
    require(state.time.dayNumber == 12);
}

static_assert(std::has_virtual_destructor_v<ISaveSectionSerializer>);
}

int main()
{
    testSerializerMetadata();
    testSerializerRoundTrip();
    testDeserializeFailureDoesNotChangeOwnedSection();
    testDifferentSectionRemainsUntouched();
}
