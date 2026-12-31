#pragma once

#include "ChoiceConditionEvaluator.h"
#include "../Context/GameContext.h"

// Reads generic engine state through GameContext. Value identifiers use:
// time/day_number, time/minute_of_day
// world/location/<location-id>
// character/<id>/needs/{food,water,energy}
// character/<id>/condition/{health,mood}
// character/<id>/attributes/<attribute-id>
// character/<id>/relationships/<metric-id>
// character/<id>/rest/sleeping (flag)
class GameContextChoiceConditionValueProvider final
    : public IChoiceConditionValueProvider
{
public:
    explicit GameContextChoiceConditionValueProvider(
        const GameContext& context) noexcept
        : m_context(context)
    {
    }

    std::optional<double> readNumber(
        const ChoiceAvailabilityQuery& query,
        std::string_view valueId) const noexcept override;

    std::optional<bool> readFlag(
        const ChoiceAvailabilityQuery& query,
        std::string_view valueId) const noexcept override;

private:
    const GameContext& m_context;
};
