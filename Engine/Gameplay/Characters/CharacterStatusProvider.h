#pragma once

#include "../../Core/GameState/CharacterData.h"
#include "../../Presentation/Overlay/CharacterStatus.h"

#include <optional>
#include <string>
#include <vector>

// The metric is deliberately limited to values currently represented by
// CharacterData. Province-specific facts can be added as separate sources
// when their gameplay models are introduced.
enum class CharacterStatusMetric
{
    Health,
    Mood,
    Food,
    Water,
    Energy
};

struct CharacterStatusRule
{
    std::string id;
    std::string icon;
    std::string tooltip;
    CharacterStatusMetric metric = CharacterStatusMetric::Health;
    std::optional<int> minimumInclusive;
    std::optional<int> maximumInclusive;
    int order = 0;
};

class CharacterStatusProvider
{
public:
    explicit CharacterStatusProvider(std::vector<CharacterStatusRule> rules = {});

    CharacterStatusList collect(const CharacterData& character) const;

private:
    static int valueFor(
        const CharacterData& character,
        CharacterStatusMetric metric) noexcept;

    std::vector<CharacterStatusRule> m_rules;
};
