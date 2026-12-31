#pragma once

#include "VariableStore.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <type_traits>
#include <variant>

struct ContinueInstruction
{
    std::string nextPointId;
};

struct WaitForChoiceInstruction
{
    std::string choiceSetId;
    std::string resumePointId;
};

struct WaitForGameTimeInstruction
{
    std::int64_t targetGameMinute = 0;
    std::string resumePointId;
};

struct WaitForEventInstruction
{
    std::string eventId;
    std::string resumePointId;
};

struct CallInstruction
{
    std::string scenarioId;
    std::string fragmentId;
    std::string returnPointId;
    VariableStore arguments;
};

struct ReturnInstruction
{
};

struct CompleteInstruction
{
};

// A typed, data-only result produced by one scenario fragment.
// It describes the next control-flow operation; it does not execute it.
using ScenarioInstruction = std::variant<
    ContinueInstruction,
    WaitForChoiceInstruction,
    WaitForGameTimeInstruction,
    WaitForEventInstruction,
    CallInstruction,
    ReturnInstruction,
    CompleteInstruction>;

inline bool isValidScenarioInstruction(const ScenarioInstruction& instruction)
{
    const auto validVariables = [](const VariableStore& variables)
    {
        for (const auto& [name, value] : variables.values())
        {
            if (name.empty())
                return false;

            if (const auto* number = std::get_if<double>(&value);
                number && !std::isfinite(*number))
                return false;
        }

        return true;
    };

    return std::visit(
        [&validVariables](const auto& value)
        {
            using T = std::decay_t<decltype(value)>;

            if constexpr (std::is_same_v<T, ContinueInstruction>)
                return !value.nextPointId.empty();
            else if constexpr (std::is_same_v<T, WaitForChoiceInstruction>)
                return !value.choiceSetId.empty()
                    && !value.resumePointId.empty();
            else if constexpr (std::is_same_v<T, WaitForGameTimeInstruction>)
                return value.targetGameMinute >= 0
                    && !value.resumePointId.empty();
            else if constexpr (std::is_same_v<T, WaitForEventInstruction>)
                return !value.eventId.empty()
                    && !value.resumePointId.empty();
            else if constexpr (std::is_same_v<T, CallInstruction>)
                return !value.scenarioId.empty()
                    && !value.fragmentId.empty()
                    && !value.returnPointId.empty()
                    && validVariables(value.arguments);
            else
                return true;
        },
        instruction);
}
