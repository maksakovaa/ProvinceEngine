#pragma once

#include <cstddef>
#include <string>
#include <vector>

enum class ChoiceConditionKind
{
    NumericComparison,
    Flag,
    All,
    Any,
    Not
};

enum class ChoiceNumericComparison
{
    Equal,
    NotEqual,
    Less,
    LessOrEqual,
    Greater,
    GreaterOrEqual
};

// Declarative condition tree. Leaf nodes read a value by ID; composite nodes
// combine child conditions. It contains no callbacks or game-specific rules.
struct ChoiceCondition
{
    ChoiceConditionKind kind = ChoiceConditionKind::All;
    std::string valueId;
    ChoiceNumericComparison comparison = ChoiceNumericComparison::Equal;
    double number = 0.0;
    bool expectedFlag = true;
    std::vector<ChoiceCondition> children;
};

struct ChoiceConditionLimits
{
    static constexpr std::size_t MaxDepth = 32;
    static constexpr std::size_t MaxNodes = 256;
};

bool isValidChoiceCondition(const ChoiceCondition& condition) noexcept;
