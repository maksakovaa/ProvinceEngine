#pragma once

#include "ChoiceAvailability.h"

#include <optional>
#include <string_view>

// Read-only value source. Implementations should be deterministic for an unchanged
// game state. Any object referenced by ChoiceConditionEvaluator must outlive it.
class IChoiceConditionValueProvider
{
public:
    virtual ~IChoiceConditionValueProvider() = default;

    // Missing values are represented by nullopt and make the leaf false.
    virtual std::optional<double> readNumber(
        const ChoiceAvailabilityQuery& query,
        std::string_view valueId) const noexcept = 0;

    virtual std::optional<bool> readFlag(
        const ChoiceAvailabilityQuery& query,
        std::string_view valueId) const noexcept = 0;
};

class ChoiceConditionEvaluator final : public IChoiceAvailabilityEvaluator
{
public:
    explicit ChoiceConditionEvaluator(
        const IChoiceConditionValueProvider& values) noexcept
        : m_values(values)
    {
    }

    bool isAvailable(
        const ChoiceAvailabilityQuery& query) const noexcept override;

private:
    const IChoiceConditionValueProvider& m_values;
};
