#include "../../../Engine/Gameplay/Characters/CharacterStatusCoordinator.h"

#include <cstdlib>
#include <iostream>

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

CharacterClothingStatusConfig clothingConfig()
{
    CharacterClothingStatusConfig config;
    config.outfitPresentations.emplace(
        CharacterOutfitType::Jeans,
        CharacterClothingStatusPresentation{"jeans", "Wearing jeans"});
    config.fullyNude = {"nude", "No clothing or underwear"};
    config.noUnderwear = {"nude", "No underwear under the outfit"};
    return config;
}

void testCombinesGeneralAndClothingStatusesInDisplayOrder()
{
    CharacterData character;
    character.condition.health = 10;
    character.clothing.outfitType = CharacterOutfitType::Jeans;
    character.clothing.underwearWorn = false;

    CharacterStatusProvider general({
        {"low_health", "health", "Health is low",
            CharacterStatusMetric::Health, std::nullopt, 20, 10}
    });
    CharacterClothingStatusProvider clothing(clothingConfig());
    CharacterStatusCoordinator coordinator(general, clothing);

    const auto visible = coordinator.collect(character).visibleInDisplayOrder();
    require(visible.size() == 3,
            "general and clothing providers contribute to one list");
    require(visible[0].id == "dress"
                && visible[1].id == "nude"
                && visible[2].id == "low_health",
            "combined statuses follow configured display order");
}

void testClothingStatusOverridesDuplicateGeneralId()
{
    CharacterData character;
    character.condition.health = 10;
    character.clothing.outfitType = CharacterOutfitType::Jeans;
    character.clothing.underwearWorn = true;

    CharacterStatusProvider general({
        {"dress", "generic_dress", "Generic dress status",
            CharacterStatusMetric::Health, std::nullopt, 20, 1}
    });
    CharacterClothingStatusProvider clothing(clothingConfig());
    CharacterStatusCoordinator coordinator(general, clothing);

    const auto combined = coordinator.collect(character);
    require(combined.all().size() == 1,
            "duplicate status IDs are merged instead of duplicated");
    require(combined.all()[0].icon == "jeans"
                && combined.all()[0].tooltip == "Wearing jeans",
            "clothing provider has documented precedence for duplicate IDs");
}

void testMissingMetadataDoesNotCreateEntries()
{
    CharacterData character;
    CharacterStatusProvider general;
    CharacterClothingStatusProvider clothing;
    CharacterStatusCoordinator coordinator(general, clothing);

    require(coordinator.collect(character).all().empty(),
            "providers without matching metadata produce no status entries");
}
}

int main()
{
    testCombinesGeneralAndClothingStatusesInDisplayOrder();
    testClothingStatusOverridesDuplicateGeneralId();
    testMissingMetadataDoesNotCreateEntries();
    std::cout << "All CharacterStatusCoordinator tests passed\n";
    return 0;
}
