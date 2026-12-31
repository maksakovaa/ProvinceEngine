#include "ChoiceCondition.h"

#include <cmath>

namespace
{
bool validate(
    const ChoiceCondition& condition,
    std::size_t depth,
    std::size_t& nodeCount) noexcept
{
    if (depth > ChoiceConditionLimits::MaxDepth
        || ++nodeCount > ChoiceConditionLimits::MaxNodes)
        return false;

    switch (condition.kind)
    {
    case ChoiceConditionKind::NumericComparison:
    {
        const bool validComparison =
            condition.comparison == ChoiceNumericComparison::Equal
            || condition.comparison == ChoiceNumericComparison::NotEqual
            || condition.comparison == ChoiceNumericComparison::Less
            || condition.comparison == ChoiceNumericComparison::LessOrEqual
            || condition.comparison == ChoiceNumericComparison::Greater
            || condition.comparison == ChoiceNumericComparison::GreaterOrEqual;
        return !condition.valueId.empty()
            && condition.children.empty()
            && std::isfinite(condition.number)
            && validComparison;
    }

    case ChoiceConditionKind::Flag:
        return !condition.valueId.empty()
            && condition.children.empty();

    case ChoiceConditionKind::All:
    case ChoiceConditionKind::Any:
        if (!condition.valueId.empty() || condition.children.empty())
            return false;
        break;

    case ChoiceConditionKind::Not:
        if (!condition.valueId.empty() || condition.children.size() != 1)
            return false;
        break;

    default:
        return false;
    }

    for (const auto& child : condition.children)
    {
        if (!validate(child, depth + 1, nodeCount))
            return false;
    }

    return true;
}
}

bool isValidChoiceCondition(const ChoiceCondition& condition) noexcept
{
    std::size_t nodeCount = 0;
    return validate(condition, 1, nodeCount);
}
