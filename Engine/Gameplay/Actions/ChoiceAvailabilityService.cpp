#include "ChoiceAvailabilityService.h"

#include <variant>

ChoiceAvailabilityResult ChoiceAvailabilityService::availableOptions(
    const ChoiceRegistry& registry,
    const ScenarioInstanceState& instance,
    std::string_view choiceSetId,
    const IChoiceAvailabilityEvaluator& evaluator) const
{
    if (instance.instanceId.empty() || instance.scenarioId.empty()
        || choiceSetId.empty())
        return {ChoiceAvailabilityStatus::InvalidRequest, {}};

    const auto* wait = std::get_if<PlayerChoiceWait>(&instance.waitState);
    if (!wait || wait->choiceSetId != choiceSetId)
        return {ChoiceAvailabilityStatus::InstanceNotWaiting, {}};

    const ChoiceSet* choiceSet = registry.find(choiceSetId);
    if (!choiceSet)
        return {ChoiceAvailabilityStatus::ChoiceSetNotFound, {}};

    ChoiceAvailabilityResult result;
    result.status = ChoiceAvailabilityStatus::Evaluated;
    result.options.reserve(choiceSet->options.size());

    for (const auto& option : choiceSet->options)
    {
        if (!option.enabled)
            continue;

        const ChoiceAvailabilityQuery query{
            instance.instanceId,
            instance.scenarioId,
            choiceSetId,
            option.optionId,
            option.condition ? &*option.condition : nullptr};

        if (evaluator.isAvailable(query))
            result.options.push_back(option);
    }

    return result;
}
