#pragma once

#include "ChoiceSet.h"

#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

enum class ChoiceRegistrationStatus
{
    Registered,
    InvalidChoiceSet,
    AlreadyRegistered
};

class ChoiceRegistry final
{
public:
    ChoiceRegistrationStatus registerChoiceSet(ChoiceSet choiceSet);
    // Registers a complete batch or leaves the registry unchanged.
    ChoiceRegistrationStatus registerChoiceSets(std::vector<ChoiceSet> choiceSets);

    const ChoiceSet* find(std::string_view choiceSetId) const;
    const ChoiceOption* findOption(
        std::string_view choiceSetId,
        std::string_view optionId) const;

    bool contains(std::string_view choiceSetId) const;
    std::size_t size() const noexcept { return m_choiceSets.size(); }

private:
    std::map<std::string, ChoiceSet, std::less<>> m_choiceSets;
};
