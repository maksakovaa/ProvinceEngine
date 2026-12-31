#pragma once

#include "ChoiceSet.h"

#include <cstddef>
#include <map>
#include <string>
#include <string_view>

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

    const ChoiceSet* find(std::string_view choiceSetId) const;
    const ChoiceOption* findOption(
        std::string_view choiceSetId,
        std::string_view optionId) const;

    bool contains(std::string_view choiceSetId) const;
    std::size_t size() const noexcept { return m_choiceSets.size(); }

private:
    std::map<std::string, ChoiceSet, std::less<>> m_choiceSets;
};
