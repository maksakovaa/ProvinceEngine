#include "CharacterClothingStatusProvider.h"

#include <utility>

namespace
{
bool hasTooltip(const CharacterClothingStatusPresentation& presentation)
{
    return !presentation.tooltip.empty();
}

void addStatus(
    CharacterStatusList& result,
    const char* id,
    const CharacterClothingStatusPresentation& presentation,
    int order)
{
    if (!hasTooltip(presentation))
        return;

    result.add({
        id,
        presentation.icon,
        presentation.tooltip,
        order,
        true
    });
}
}

CharacterClothingStatusProvider::CharacterClothingStatusProvider(
    CharacterClothingStatusConfig config)
    : m_config(std::move(config))
{
}

CharacterStatusList CharacterClothingStatusProvider::collect(
    const CharacterData& character) const
{
    CharacterStatusList result;
    const auto& clothing = character.clothing;

    // Province does not show a dress status for being naked or wearing only
    // a towel. Other outfit categories use content-provided presentation.
    if (clothing.outfitType != CharacterOutfitType::None
        && clothing.outfitType != CharacterOutfitType::Towel)
    {
        const auto outfit = m_config.outfitPresentations.find(clothing.outfitType);
        if (clothing.dirty)
        {
            addStatus(
                result, "dress", m_config.dirtyOutfit, m_config.dressOrder);
        }
        else if (outfit != m_config.outfitPresentations.end())
        {
            addStatus(
                result, "dress", outfit->second, m_config.dressOrder);
        }
    }

    // Mirrors the legacy set_statuses branches:
    // None -> fully nude / underwear only; Towel -> towel; Swimsuit -> no
    // separate nude indicator; other outfits -> nude indicator only when
    // underwear is absent. The legacy skirt/modesty wording needs additional
    // state and is intentionally not guessed here.
    switch (clothing.outfitType)
    {
    case CharacterOutfitType::None:
        if (clothing.underwearWorn)
        {
            addStatus(
                result, "nude", m_config.underwearOnly, m_config.nudeOrder);
        }
        else
        {
            addStatus(
                result, "nude", m_config.fullyNude, m_config.nudeOrder);
        }
        break;

    case CharacterOutfitType::Towel:
        addStatus(result, "nude", m_config.towel, m_config.nudeOrder);
        break;

    case CharacterOutfitType::Swimsuit:
        break;

    default:
        if (!clothing.underwearWorn)
        {
            addStatus(
                result, "nude", m_config.noUnderwear, m_config.nudeOrder);
        }
        break;
    }

    return result;
}
