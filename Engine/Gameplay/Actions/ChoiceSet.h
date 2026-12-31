#pragma once

#include <string>
#include <vector>

// Presentation data for one player-visible option. The selected option ID,
// rather than executable behavior, is delivered to the waiting scenario.
struct ChoiceOption
{
    std::string optionId;
    std::string text;
    bool enabled = true;
};

struct ChoiceSet
{
    std::string choiceSetId;
    std::vector<ChoiceOption> options;
};
