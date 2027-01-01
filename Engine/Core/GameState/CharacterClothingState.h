#pragma once

// The current outfit category is a gameplay fact. It is intentionally not
// coupled to icon names, localized labels, wardrobe UI, or rendering.
enum class CharacterOutfitType
{
    None,
    Towel,
    Swimsuit,
    Sundress,
    SchoolUniform,
    WaitressUniform,
    Sportswear,
    Jeans,
    Skirt,
    Casual,
    Evening,
    Office,
    Revealing,
    BlouseAndShorts,
    Other
};

// Persistent clothing facts needed by gameplay and derived status providers.
// skirtStyle is explicit wardrobe metadata: the legacy game did not derive
// skirt coverage solely from the outfit's display category.
struct CharacterClothingState
{
    CharacterOutfitType outfitType = CharacterOutfitType::None;
    bool underwearWorn = false;
    bool stockingsWorn = false;
    bool dirty = false;
    bool skirtStyle = false;
};
