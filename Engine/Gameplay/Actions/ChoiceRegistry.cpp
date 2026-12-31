#include "ChoiceRegistry.h"

#include <set>
#include <utility>

namespace
{
bool isValid(const ChoiceSet& choiceSet)
{
    if (choiceSet.choiceSetId.empty() || choiceSet.options.empty())
        return false;

    std::set<std::string> optionIds;
    for (const auto& option : choiceSet.options)
    {
        if (option.optionId.empty() || option.text.empty()
            || (option.condition && !isValidChoiceCondition(*option.condition))
            || !optionIds.insert(option.optionId).second)
            return false;
    }
    return true;
}
}

ChoiceRegistrationStatus ChoiceRegistry::registerChoiceSet(ChoiceSet choiceSet)
{
    std::vector<ChoiceSet> batch;
    batch.push_back(std::move(choiceSet));
    return registerChoiceSets(std::move(batch));
}

ChoiceRegistrationStatus ChoiceRegistry::registerChoiceSets(
    std::vector<ChoiceSet> choiceSets)
{
    std::set<std::string> incomingIds;
    for (const auto& choiceSet : choiceSets)
    {
        if (!isValid(choiceSet))
            return ChoiceRegistrationStatus::InvalidChoiceSet;

        if (m_choiceSets.find(choiceSet.choiceSetId) != m_choiceSets.end()
            || !incomingIds.insert(choiceSet.choiceSetId).second)
            return ChoiceRegistrationStatus::AlreadyRegistered;
    }

    // Allocate all new nodes before mutating the live registry. If staging
    // throws, the live registry remains untouched.
    std::map<std::string, ChoiceSet, std::less<>> staged;
    for (auto& choiceSet : choiceSets)
        staged.emplace(choiceSet.choiceSetId, std::move(choiceSet));

    // map::merge transfers preallocated nodes and keeps references to existing
    // registry entries stable.
    m_choiceSets.merge(staged);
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
