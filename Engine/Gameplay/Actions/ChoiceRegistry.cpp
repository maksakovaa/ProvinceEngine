#include "ChoiceRegistry.h"

#include <set>
#include <utility>

ChoiceRegistrationStatus ChoiceRegistry::registerChoiceSet(ChoiceSet choiceSet)
{
    if (choiceSet.choiceSetId.empty() || choiceSet.options.empty())
        return ChoiceRegistrationStatus::InvalidChoiceSet;

    std::set<std::string> optionIds;
    for (const auto& option : choiceSet.options)
    {
        if (option.optionId.empty() || option.text.empty()
            || (option.condition && !isValidChoiceCondition(*option.condition))
            || !optionIds.insert(option.optionId).second)
            return ChoiceRegistrationStatus::InvalidChoiceSet;
    }

    if (m_choiceSets.find(choiceSet.choiceSetId) != m_choiceSets.end())
        return ChoiceRegistrationStatus::AlreadyRegistered;

    m_choiceSets.emplace(choiceSet.choiceSetId, std::move(choiceSet));
    return ChoiceRegistrationStatus::Registered;
}

const ChoiceSet* ChoiceRegistry::find(std::string_view choiceSetId) const
{
    const auto it = m_choiceSets.find(choiceSetId);
    return it == m_choiceSets.end() ? nullptr : &it->second;
}

const ChoiceOption* ChoiceRegistry::findOption(
    std::string_view choiceSetId,
    std::string_view optionId) const
{
    const ChoiceSet* choiceSet = find(choiceSetId);
    if (!choiceSet)
        return nullptr;

    for (const auto& option : choiceSet->options)
    {
        if (option.optionId == optionId)
            return &option;
    }

    return nullptr;
}

bool ChoiceRegistry::contains(std::string_view choiceSetId) const
{
    return find(choiceSetId) != nullptr;
}
