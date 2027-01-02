#include "CharacterStatusContentLoader.h"

#include <nlohmann/json.hpp>

#include <array>
#include <string>
#include <stdexcept>
#include <utility>

namespace
{
using Json = nlohmann::json;

std::string localizedText(
    const Json& value,
    std::string_view locale,
    const std::string& path)
{
    if (!value.is_object())
        throw std::runtime_error(path + " must be an object of localized strings");

    const auto requested = value.find(std::string(locale));
    if (requested != value.end() && requested->is_string())
        return requested->get<std::string>();

    const auto english = value.find("en");
    if (english != value.end() && english->is_string())
        return english->get<std::string>();

    throw std::runtime_error(path + " must contain a string for locale or en");
}

CharacterClothingStatusPresentation readPresentation(
    const Json& value,
    std::string_view locale,
    const std::string& path)
{
    if (!value.is_object())
        throw std::runtime_error(path + " must be an object");

    const auto icon = value.find("icon");
    const auto tooltip = value.find("tooltip");
    if (icon == value.end() || !icon->is_string()
        || tooltip == value.end())
        throw std::runtime_error(path + " requires icon and tooltip");

    return {
        icon->get<std::string>(),
        localizedText(*tooltip, locale, path + ".tooltip")
    };
}

CharacterOutfitType outfitType(std::string_view name)
{
    static constexpr std::array values{
        std::pair{"swimsuit", CharacterOutfitType::Swimsuit},
        std::pair{"sundress", CharacterOutfitType::Sundress},
        std::pair{"school_uniform", CharacterOutfitType::SchoolUniform},
        std::pair{"waitress_uniform", CharacterOutfitType::WaitressUniform},
        std::pair{"sportswear", CharacterOutfitType::Sportswear},
        std::pair{"jeans", CharacterOutfitType::Jeans},
        std::pair{"skirt", CharacterOutfitType::Skirt},
        std::pair{"casual", CharacterOutfitType::Casual},
        std::pair{"evening", CharacterOutfitType::Evening},
        std::pair{"office", CharacterOutfitType::Office},
        std::pair{"revealing", CharacterOutfitType::Revealing},
        std::pair{"blouse_and_shorts", CharacterOutfitType::BlouseAndShorts},
        std::pair{"other", CharacterOutfitType::Other}
    };

    for (const auto& [id, type] : values)
        if (id == name)
            return type;

    throw std::runtime_error("unknown outfit type: " + std::string(name));
}

int readOrder(const Json& value, const char* key, int fallback)
{
    const auto found = value.find(key);
    if (found == value.end())
        return fallback;
    if (!found->is_number_integer())
        throw std::runtime_error(std::string(key) + " must be an integer");
    return found->get<int>();
}
}

CharacterStatusContentLoadResult CharacterStatusContentLoader::load(
    std::string_view json,
    std::string_view locale) const
{
    CharacterStatusContentLoadResult result;
    try
    {
        const auto root = Json::parse(json);
        if (!root.is_object())
            throw std::runtime_error("root must be an object");

        const auto outfits = root.find("outfits");
        const auto states = root.find("states");
        const auto orders = root.find("orders");
        if (outfits == root.end() || !outfits->is_object())
            throw std::runtime_error("$.outfits must be an object");
        if (states == root.end() || !states->is_object())
            throw std::runtime_error("$.states must be an object");
        if (orders != root.end() && !orders->is_object())
            throw std::runtime_error("$.orders must be an object");

        for (auto it = outfits->begin(); it != outfits->end(); ++it)
        {
            result.config.outfitPresentations.emplace(
                outfitType(it.key()),
                readPresentation(it.value(), locale, "$.outfits." + it.key()));
        }

        const auto readState = [&](const char* key)
        {
            const auto found = states->find(key);
            if (found == states->end())
                throw std::runtime_error(std::string("$.states.") + key + " is required");
            return readPresentation(
                *found, locale, std::string("$.states.") + key);
        };

        result.config.dirtyOutfit = readState("dirty_outfit");
        result.config.fullyNude = readState("fully_nude");
        result.config.underwearOnly = readState("underwear_only");
        result.config.towel = readState("towel");
        result.config.noUnderwear = readState("no_underwear");

        if (orders != root.end())
        {
            result.config.dressOrder = readOrder(*orders, "dress", 2);
            result.config.nudeOrder = readOrder(*orders, "nude", 3);
        }

        result.succeeded = true;
    }
    catch (const std::exception& exception)
    {
        result.errorPath = "$";
        result.message = exception.what();
    }
    return result;
}
