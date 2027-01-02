#include "../../../Engine/Gameplay/Characters/CharacterStatusContentLoader.h"

#include <cstdlib>
#include <iostream>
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

const std::string validJson = R"({
    "orders": {"dress": 7, "nude": 8},
    "outfits": {
        "jeans": {
            "icon": "jeans_icon",
            "tooltip": {"en": "Jeans", "ru": "Джинсы"}
        }
    },
    "states": {
        "dirty_outfit": {"icon": "dirty", "tooltip": {"en": "Dirty", "ru": "Грязная одежда"}},
        "fully_nude": {"icon": "nude", "tooltip": {"en": "Nude", "ru": "Без одежды"}},
        "underwear_only": {"icon": "", "tooltip": {"en": "Underwear", "ru": "Нижнее бельё"}},
        "towel": {"icon": "towel", "tooltip": {"en": "Towel", "ru": "Полотенце"}},
        "no_underwear": {"icon": "no_underwear", "tooltip": {"en": "No underwear", "ru": "Без белья"}}
    }
})";

void testLoadsLocalizedMetadata()
{
    const auto result = CharacterStatusContentLoader{}.load(validJson, "ru");
    require(result.succeeded, "valid status content loads");
    const auto found = result.config.outfitPresentations.find(
        CharacterOutfitType::Jeans);
    require(found != result.config.outfitPresentations.end(),
            "outfit metadata is mapped to the character outfit type");
    require(found->second.icon == "jeans_icon"
                && found->second.tooltip == "Джинсы",
            "requested locale is selected");
    require(result.config.dressOrder == 7 && result.config.nudeOrder == 8,
            "display order is loaded from content");
}

void testFallsBackToEnglish()
{
    auto json = validJson;
    const auto position = json.find(R"(, "ru": "Джинсы")");
    json.erase(position, std::string(R"(, "ru": "Джинсы")").size());
    const auto result = CharacterStatusContentLoader{}.load(json, "fi");
    require(result.succeeded, "missing locale falls back to English");
    require(result.config.outfitPresentations.at(
                CharacterOutfitType::Jeans).tooltip == "Jeans",
            "English tooltip is used as fallback");
}

void testRejectsUnknownOutfit()
{
    auto json = validJson;
    const auto position = json.find("jeans");
    json.replace(position, 5, "unknown");
    const auto result = CharacterStatusContentLoader{}.load(json);
    require(!result.succeeded, "unknown outfit identifiers are rejected");
    require(!result.message.empty(), "load error is reported");
}

void testRejectsMissingRequiredState()
{
    auto json = validJson;
    const auto position = json.find(R"(        "towel":)");
    const auto end = json.find('\n', json.find("        }", position) + 9);
    json.erase(position, end - position);
    const auto result = CharacterStatusContentLoader{}.load(json);
    require(!result.succeeded, "missing required state metadata is rejected");
}
}

int main()
{
    testLoadsLocalizedMetadata();
    testFallsBackToEnglish();
    testRejectsUnknownOutfit();
    testRejectsMissingRequiredState();
    std::cout << "All CharacterStatusContentLoader tests passed\n";
    return 0;
}
