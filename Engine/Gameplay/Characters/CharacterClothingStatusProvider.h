#pragma once

#include "../../Core/GameState/CharacterData.h"
#include "../../Presentation/Overlay/CharacterStatus.h"

#include <string>
#include <unordered_map>
#include <utility>

struct CharacterClothingStatusPresentation
{
    std::string icon;
    std::string tooltip;
};

struct CharacterClothingStatusConfig
{
    // Presentation metadata is supplied by content/integration. Gameplay does
    // not own localized strings or icon resource names.
    std::unordered_map<CharacterOutfitType, CharacterClothingStatusPresentation>
        outfitPresentations;

    CharacterClothingStatusPresentation dirtyOutfit;
    CharacterClothingStatusPresentation fullyNude;
    CharacterClothingStatusPresentation underwearOnly;
    CharacterClothingStatusPresentation towel;
    CharacterClothingStatusPresentation noUnderwear;

    int dressOrder = 2;
    int nudeOrder = 3;
};

class CharacterClothingStatusProvider
{
public:
    explicit CharacterClothingStatusProvider(
        CharacterClothingStatusConfig config = {});

    CharacterStatusList collect(const CharacterData& character) const;

    void setConfig(CharacterClothingStatusConfig config)
    {
        m_config = std::move(config);
    }

private:
    CharacterClothingStatusConfig m_config;
};
