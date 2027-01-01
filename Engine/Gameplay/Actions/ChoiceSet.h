#pragma once

#include "ChoiceCondition.h"

#include <optional>
#include <string>
#include <vector>

// Presentation data for one player-visible option. The selected option ID,
// rather than executable behavior, is delivered to the waiting scenario.
struct ChoiceOption
{
    std::string optionId;
    std::string text;
    bool enabled = true;
    std::optional<ChoiceCondition> condition;
};

struct ChoiceSet
{
    std::string choiceSetId;
    std::vector<ChoiceOption> options;
    // Optional narrative prompt displayed above the available options.
    std::string prompt;
};
