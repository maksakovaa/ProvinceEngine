#pragma once

#include "ChoiceAvailability.h"
#include "ChoiceRegistry.h"
#include "../Scenarios/ScenarioInstanceState.h"

#include <string>
#include <vector>

enum class ChoiceAvailabilityStatus
{
    Evaluated,
    InvalidRequest,
    InstanceNotWaiting,
    ChoiceSetNotFound
};

struct ChoiceAvailabilityResult
{
    ChoiceAvailabilityStatus status = ChoiceAvailabilityStatus::InvalidRequest;
    std::vector<ChoiceOption> options;

    bool succeeded() const noexcept
    {
        return status == ChoiceAvailabilityStatus::Evaluated;
    }
};

class ChoiceAvailabilityService final
{
public:
    ChoiceAvailabilityResult availableOptions(
        const ChoiceRegistry& registry,
        const ScenarioInstanceState& instance,
        std::string_view choiceSetId,
        const IChoiceAvailabilityEvaluator& evaluator) const;
};
