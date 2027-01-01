#include "CharactersSaveSerializer.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
bool readInt(const SaveValue& value, int& output)
{
    if (value.is_number_unsigned())
    {
        const auto number = value.get<std::uint64_t>();
        if (number > static_cast<std::uint64_t>(
                std::numeric_limits<int>::max()))
            return false;

        output = static_cast<int>(number);
        return true;
    }

    if (value.is_number_integer())
    {
        const auto number = value.get<std::int64_t>();
        if (number < std::numeric_limits<int>::min()
            || number > std::numeric_limits<int>::max())
            return false;

        output = static_cast<int>(number);
        return true;
    }

    return false;
}

bool readIntField(
    const SaveValue& object,
    const char* key,
    int& output)
{
    return object.is_object()
        && object.contains(key)
        && readInt(object.at(key), output);
}

bool readStringField(
    const SaveValue& object,
    const char* key,
    std::string& output)
{
    if (!object.is_object()
        || !object.contains(key)
        || !object.at(key).is_string())
        return false;

    output = object.at(key).get<std::string>();
    return true;
}

bool readIntegerMap(
    const SaveValue& value,
    std::unordered_map<std::string, int>& output)
{
    if (!value.is_object())
        return false;

    std::unordered_map<std::string, int> parsed;
    parsed.reserve(value.size());

    for (auto it = value.begin(); it != value.end(); ++it)
    {
        int number = 0;
        if (!readInt(it.value(), number))
            return false;

        parsed.emplace(it.key(), number);
    }

    output.swap(parsed);
    return true;
}

bool readEffects(const SaveValue& value, std::vector<CharacterEffect>& output)
{
    if (!value.is_array())
        return false;

    std::vector<CharacterEffect> parsed;
    parsed.reserve(value.size());
    for (const auto& item : value)
    {
        if (!item.is_object()
            || !item.contains("id")
            || !item.at("id").is_string()
            || !item.contains("remainingGameMinutes")
            || !item.contains("stacks"))
            return false;

        CharacterEffect effect;
        effect.id = item.at("id").get<std::string>();
        if (!item.at("remainingGameMinutes").is_null())
        {
            int remaining = 0;
            if (!readInt(item.at("remainingGameMinutes"), remaining))
                return false;
            effect.remainingGameMinutes = remaining;
        }
        if (!readInt(item.at("stacks"), effect.stacks))
            return false;
        parsed.push_back(std::move(effect));
    }

    output.swap(parsed);
    return true;
}


const char* outfitTypeName(CharacterOutfitType type)
{
    switch (type)
    {
    case CharacterOutfitType::None: return "none";
    case CharacterOutfitType::Towel: return "towel";
    case CharacterOutfitType::Swimsuit: return "swimsuit";
    case CharacterOutfitType::Sundress: return "sundress";
    case CharacterOutfitType::SchoolUniform: return "school_uniform";
    case CharacterOutfitType::WaitressUniform: return "waitress_uniform";
    case CharacterOutfitType::Sportswear: return "sportswear";
    case CharacterOutfitType::Jeans: return "jeans";
    case CharacterOutfitType::Skirt: return "skirt";
    case CharacterOutfitType::Casual: return "casual";
    case CharacterOutfitType::Evening: return "evening";
    case CharacterOutfitType::Office: return "office";
    case CharacterOutfitType::Revealing: return "revealing";
    case CharacterOutfitType::BlouseAndShorts: return "blouse_and_shorts";
    case CharacterOutfitType::Other: return "other";
    }
    return nullptr;
}

bool readOutfitType(const SaveValue& value, CharacterOutfitType& output)
{
    if (!value.is_string())
        return false;
    const auto name = value.get<std::string>();
    if (name == "none") output = CharacterOutfitType::None;
    else if (name == "towel") output = CharacterOutfitType::Towel;
    else if (name == "swimsuit") output = CharacterOutfitType::Swimsuit;
    else if (name == "sundress") output = CharacterOutfitType::Sundress;
    else if (name == "school_uniform") output = CharacterOutfitType::SchoolUniform;
    else if (name == "waitress_uniform") output = CharacterOutfitType::WaitressUniform;
    else if (name == "sportswear") output = CharacterOutfitType::Sportswear;
    else if (name == "jeans") output = CharacterOutfitType::Jeans;
    else if (name == "skirt") output = CharacterOutfitType::Skirt;
    else if (name == "casual") output = CharacterOutfitType::Casual;
    else if (name == "evening") output = CharacterOutfitType::Evening;
    else if (name == "office") output = CharacterOutfitType::Office;
    else if (name == "revealing") output = CharacterOutfitType::Revealing;
    else if (name == "blouse_and_shorts") output = CharacterOutfitType::BlouseAndShorts;
    else if (name == "other") output = CharacterOutfitType::Other;
    else return false;
    return true;
}

bool readClothing(const SaveValue& value, CharacterClothingState& output)
{
    if (!value.is_object()
        || !value.contains("outfitType")
        || !readOutfitType(value.at("outfitType"), output.outfitType)
        || !value.contains("underwearWorn")
        || !value.at("underwearWorn").is_boolean()
        || !value.contains("stockingsWorn")
        || !value.at("stockingsWorn").is_boolean()
        || !value.contains("dirty")
        || !value.at("dirty").is_boolean()
        || !value.contains("skirtStyle")
        || !value.at("skirtStyle").is_boolean())
        return false;

    output.underwearWorn = value.at("underwearWorn").get<bool>();
    output.stockingsWorn = value.at("stockingsWorn").get<bool>();
    output.dirty = value.at("dirty").get<bool>();
    output.skirtStyle = value.at("skirtStyle").get<bool>();
    return true;
}

bool readCharacter(
    const SaveValue& value,
    CharacterData& character)
{
    if (!value.is_object())
        return false;

    if (!readStringField(value, "id", character.identity.id)
        || !readStringField(value, "displayName", character.identity.displayName))
        return false;

    if (!value.contains("attributes")
        || !readIntegerMap(value.at("attributes"), character.attributes.values))
        return false;

    if (!value.contains("needs") || !value.at("needs").is_object()
        || !readIntField(value.at("needs"), "food", character.needs.food)
        || !readIntField(value.at("needs"), "water", character.needs.water)
        || !readIntField(value.at("needs"), "energy", character.needs.energy))
        return false;

    if (!value.contains("needsProgress")
        || !value.at("needsProgress").is_object()
        || !readIntField(value.at("needsProgress"), "hungryTime",
                         character.needsProgress.hungryTime)
        || !readIntField(value.at("needsProgress"), "noSleepTime",
                         character.needsProgress.noSleepTime))
        return false;

    if (!value.contains("rest") || !value.at("rest").is_object()
        || !value.at("rest").contains("isSleeping")
        || !value.at("rest").at("isSleeping").is_boolean())
        return false;

    character.rest.isSleeping =
        value.at("rest").at("isSleeping").get<bool>();

    if (!value.contains("condition")
        || !value.at("condition").is_object()
        || !readIntField(value.at("condition"), "health",
                         character.condition.health)
        || !readIntField(value.at("condition"), "mood",
                         character.condition.mood))
        return false;

    // Older character payloads did not contain clothing state.
    if (value.contains("clothing")
        && !readClothing(value.at("clothing"), character.clothing))
        return false;

    // Older character payloads did not contain effects.
    if (value.contains("effects")
        && !readEffects(value.at("effects"), character.activeEffects))
        return false;

    return true;
}

SaveError invalidCharacters(const std::string& path, const std::string& message)
{
    return {
        SaveErrorCode::SectionDeserializationFailed,
        "characters",
        path,
        message
    };
}
}

std::string_view CharactersSaveSerializer::sectionId() const noexcept
{
    return "characters";
}

std::uint32_t CharactersSaveSerializer::schemaVersion() const noexcept
{
    return 1;
}

bool CharactersSaveSerializer::required() const noexcept
{
    return true;
}

bool CharactersSaveSerializer::serialize(
    const GameState& state,
    SaveValue& value,
    SaveError& error) const
{
    std::vector<const CharacterData*> characters;
    characters.reserve(state.characters.byId.size());

    for (const auto& [id, character] : state.characters.byId)
    {
        (void)id;
        characters.push_back(&character);
    }

    std::sort(
        characters.begin(),
        characters.end(),
        [](const CharacterData* lhs, const CharacterData* rhs)
        {
            return lhs->identity.id < rhs->identity.id;
        });

    SaveValue serialized = SaveValue::array();

    for (const CharacterData* character : characters)
    {
        const char* outfitName = outfitTypeName(character->clothing.outfitType);
        if (!outfitName)
        {
            error = invalidCharacters(
                "characters." + character->identity.id + ".clothing.outfitType",
                "Unknown clothing outfit type");
            return false;
        }

        SaveValue attributes = SaveValue::object();
        for (const auto& [id, number] : character->attributes.values)
            attributes[id] = number;

        SaveValue effects = SaveValue::array();
        for (const auto& effect : character->activeEffects)
        {
            effects.push_back({
                {"id", effect.id},
                {"remainingGameMinutes", effect.remainingGameMinutes
                    ? SaveValue(*effect.remainingGameMinutes) : SaveValue(nullptr)},
                {"stacks", effect.stacks}
            });
        }

        serialized.push_back({
            {"id", character->identity.id},
            {"displayName", character->identity.displayName},
            {"attributes", std::move(attributes)},
            {"clothing", {
                {"outfitType", outfitName},
                {"underwearWorn", character->clothing.underwearWorn},
                {"stockingsWorn", character->clothing.stockingsWorn},
                {"dirty", character->clothing.dirty},
                {"skirtStyle", character->clothing.skirtStyle}
            }},
            {"needs", {
                {"food", character->needs.food},
                {"water", character->needs.water},
                {"energy", character->needs.energy}
            }},
            {"needsProgress", {
                {"hungryTime", character->needsProgress.hungryTime},
                {"noSleepTime", character->needsProgress.noSleepTime}
            }},
            {"rest", {
                {"isSleeping", character->rest.isSleeping}
            }},
            {"condition", {
                {"health", character->condition.health},
                {"mood", character->condition.mood}
            }},
            {"effects", std::move(effects)}
        });
    }

    value = std::move(serialized);
    error = {};
    return true;
}

bool CharactersSaveSerializer::deserialize(
    const SaveValue& value,
    GameState& state,
    SaveError& error) const
{
    if (!value.is_array())
    {
        error = invalidCharacters(
            "characters",
            "Expected an array of character objects");
        return false;
    }

    std::unordered_map<std::string, CharacterData> parsed;
    parsed.reserve(value.size());

    for (std::size_t index = 0; index < value.size(); ++index)
    {
        CharacterData character;
        if (!readCharacter(value[index], character))
        {
            error = invalidCharacters(
                "characters[" + std::to_string(index) + "]",
                "Character object has missing fields or invalid field types");
            return false;
        }

        const std::string id = character.identity.id;
        if (!parsed.emplace(id, std::move(character)).second)
        {
            error = invalidCharacters(
                "characters[" + std::to_string(index) + "].id",
                "Duplicate character ID");
            return false;
        }
    }

    state.characters.byId.swap(parsed);
    error = {};
    return true;
}
