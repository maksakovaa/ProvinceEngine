#include "ChoiceConditionEvaluator.h"

#include "ChoiceCondition.h"

#include <cmath>

namespace
{
bool compare(double actual, ChoiceNumericComparison comparison, double expected) noexcept
{
    switch (comparison)
    {
    case ChoiceNumericComparison::Equal: return actual == expected;
    case ChoiceNumericComparison::NotEqual: return actual != expected;
    case ChoiceNumericComparison::Less: return actual < expected;
    case ChoiceNumericComparison::LessOrEqual: return actual <= expected;
    case ChoiceNumericComparison::Greater: return actual > expected;
    case ChoiceNumericComparison::GreaterOrEqual: return actual >= expected;
    default: return false;
    }
}

bool evaluate(
    const ChoiceCondition& condition,
    const ChoiceAvailabilityQuery& query,
    const IChoiceConditionValueProvider& values) noexcept
{
    switch (condition.kind)
    {
    case ChoiceConditionKind::NumericComparison:
    {
        const auto actual = values.readNumber(query, condition.valueId);
        return actual && std::isfinite(*actual)
            && compare(*actual, condition.comparison, condition.number);
    }
    case ChoiceConditionKind::Flag:
    {
        const auto actual = values.readFlag(query, condition.valueId);
        return actual && *actual == condition.expectedFlag;
    }
    case ChoiceConditionKind::All:
        for (const auto& child : condition.children)
        {
            if (!evaluate(child, query, values))
                return false;
        }
        return true;
    case ChoiceConditionKind::Any:
        for (const auto& child : condition.children)
        {
            if (evaluate(child, query, values))
                return true;
        }
        return false;
    case ChoiceConditionKind::Not:
        return !evaluate(condition.children.front(), query, values);
    default:
        return false;
    }
}
}

bool ChoiceConditionEvaluator::isAvailable(
    const ChoiceAvailabilityQuery& query) const noexcept
{
    if (!query.condition)
        return true;

    if (!isValidChoiceCondition(*query.condition))
        return false;

    return evaluate(*query.condition, query, m_values);
}
