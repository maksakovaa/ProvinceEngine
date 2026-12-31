#pragma once

#include "ChoiceCondition.h"

#include <string>
#include <string_view>

// Read-only identifiers supplied to a game-specific availability evaluator.
// The evaluator may use injected read-only domain services to inspect state.
struct ChoiceAvailabilityQuery
{
    std::string_view instanceId;
    std::string_view scenarioId;
    std::string_view choiceSetId;
    std::string_view optionId;
    const ChoiceCondition* condition = nullptr;
};

class IChoiceAvailabilityEvaluator
{
public:
    virtual ~IChoiceAvailabilityEvaluator() = default;

    // Evaluators must be deterministic for the same game state and query.
    // The interface is noexcept so a failed condition cannot interrupt input
    // dispatch; implementations should fail closed by returning false.
    virtual bool isAvailable(
        const ChoiceAvailabilityQuery& query) const noexcept = 0;
};

// Default policy: all options pass dynamic evaluation. The static
// ChoiceOption::enabled flag is still respected by the availability service.
class AllowAllChoiceAvailabilityEvaluator final
    : public IChoiceAvailabilityEvaluator
{
public:
    bool isAvailable(
        const ChoiceAvailabilityQuery&) const noexcept override
    {
        return true;
    }
};
