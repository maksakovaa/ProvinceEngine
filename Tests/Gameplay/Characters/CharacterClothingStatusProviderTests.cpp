#include "../../../Engine/Gameplay/Characters/CharacterClothingStatusProvider.h"

#include <cstdlib>
#include <iostream>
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

CharacterClothingStatusConfig makeConfig()
{
    CharacterClothingStatusConfig config;
    config.outfitPresentations.emplace(
        CharacterOutfitType::Swimsuit,
        CharacterClothingStatusPresentation{"dress_swimsuit", "Wearing a swimsuit"});
    config.outfitPresentations.emplace(
        CharacterOutfitType::Jeans,
        CharacterClothingStatusPresentation{"dress_jeans", "Wearing jeans"});
    config.dirtyOutfit = {"dirty", "Clothing is dirty"};
    config.fullyNude = {"all_nude", "No clothing or underwear"};
    config.underwearOnly = {"", "Wearing underwear only"};
    config.towel = {"towel", "Wearing a towel"};
    config.noUnderwear = {"nude", "No underwear under the outfit"};
    return config;
}

void testOutfitStatusUsesConfiguredMetadata()
{
    CharacterData character;
    character.clothing.outfitType = CharacterOutfitType::Jeans;
    character.clothing.underwearWorn = true;

    CharacterClothingStatusProvider provider(makeConfig());
    const auto statuses = provider.collect(character);
    const auto visible = statuses.visibleInDisplayOrder();

    require(visible.size() == 1, "a regular outfit with underwear produces one dress status");
    require(visible[0].id == "dress"
                && visible[0].icon == "dress_jeans"
                && visible[0].tooltip == "Wearing jeans"
                && visible[0].order == 2,
            "dress status uses configured icon, tooltip and legacy order");
}

void testDirtyClothingOverridesOutfitPresentation()
{
    CharacterData character;
    character.clothing.outfitType = CharacterOutfitType::Jeans;
    character.clothing.dirty = true;

    CharacterClothingStatusProvider provider(makeConfig());
    const auto statuses = provider.collect(character);

    require(statuses.contains("dress"), "dirty outfit remains represented");
    require(statuses.all()[0].icon == "dirty"
                && statuses.all()[0].tooltip == "Clothing is dirty",
            "dirty clothing overrides the regular outfit presentation");
}

void testDirtyFlagOverridesEvenWithoutRegularOutfit()
{
    CharacterData character;
    character.clothing.outfitType = CharacterOutfitType::None;
    character.clothing.dirty = true;

    CharacterClothingStatusProvider provider(makeConfig());
    const auto statuses = provider.collect(character);
    require(statuses.contains("dress")
                && statuses.all()[0].icon == "dirty",
            "legacy dirty-clothing override is applied after outfit classification");
}

void testNudeStatusBranchesMatchLegacyClothingCategories()
{
    CharacterClothingStatusProvider provider(makeConfig());
    CharacterData character;

    auto statuses = provider.collect(character);
    require(statuses.contains("nude")
                && statuses.all()[0].icon == "all_nude",
            "no outfit and no underwear produces fully nude status");

    character.clothing.underwearWorn = true;
    statuses = provider.collect(character);
    require(statuses.contains("nude")
                && statuses.all()[0].icon.empty()
                && statuses.all()[0].tooltip == "Wearing underwear only",
            "underwear-only state produces the underwear status");

    character.clothing.outfitType = CharacterOutfitType::Towel;
    character.clothing.underwearWorn = false;
    statuses = provider.collect(character);
    require(statuses.contains("nude")
                && statuses.all()[0].icon == "towel",
            "towel outfit produces towel status");

    character.clothing.outfitType = CharacterOutfitType::Swimsuit;
    statuses = provider.collect(character);
    require(!statuses.contains("nude"),
            "swimsuit does not produce the separate nude status");

    character.clothing.outfitType = CharacterOutfitType::Jeans;
    statuses = provider.collect(character);
    require(statuses.contains("nude")
                && statuses.all()[1].id == "nude",
            "an outfit without underwear produces the nude status");
}

void testClothingStatusesKeepLegacyOrderAndRequireMetadata()
{
    CharacterData character;
    character.clothing.outfitType = CharacterOutfitType::Jeans;
    character.clothing.underwearWorn = false;

    auto config = makeConfig();
    config.dressOrder = 20;
    config.nudeOrder = 30;
    CharacterClothingStatusProvider provider(std::move(config));

    const auto visible = provider.collect(character).visibleInDisplayOrder();
    require(visible.size() == 2
                && visible[0].id == "dress"
                && visible[1].id == "nude",
            "dress and nude statuses use their configured legacy order");

    character.clothing.outfitType = CharacterOutfitType::Office;
    const auto missingMetadata = provider.collect(character);
    require(!missingMetadata.contains("dress"),
            "unknown outfit presentation is not guessed");
}

void testMissingTooltipDoesNotCreateStatus()
{
    CharacterData character;
    character.clothing.outfitType = CharacterOutfitType::None;

    CharacterClothingStatusConfig config;
    CharacterClothingStatusProvider provider(std::move(config));

    require(provider.collect(character).all().empty(),
            "status without localized tooltip metadata is omitted");
}
}

int main()
{
    testOutfitStatusUsesConfiguredMetadata();
    testDirtyClothingOverridesOutfitPresentation();
    testDirtyFlagOverridesEvenWithoutRegularOutfit();
    testNudeStatusBranchesMatchLegacyClothingCategories();
    testClothingStatusesKeepLegacyOrderAndRequireMetadata();
    testMissingTooltipDoesNotCreateStatus();
    std::cout << "All CharacterClothingStatusProvider tests passed\n";
    return 0;
}
