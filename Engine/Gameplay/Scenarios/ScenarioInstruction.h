#pragma once

#include "VariableStore.h"
#include "ScenarioWaitState.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

struct ContinueInstruction
{
    std::string nextPointId;
};

struct WaitForChoiceInstruction
{
    std::string choiceSetId;
    std::string resumePointId;
};

struct WaitForContinueInstruction
{
    std::string text;
    std::string resumePointId;
};

struct ShowTextSequenceInstruction
{
    std::vector<ScenarioTextLine> lines;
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
    std::uint32_t scenarioVersion = 1;
};

struct ReturnInstruction
{
};

struct CompleteInstruction
{
};

using ScenarioInstruction = std::variant<
    ContinueInstruction,
    WaitForChoiceInstruction,
    WaitForContinueInstruction,
    ShowTextSequenceInstruction,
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
            else if constexpr (std::is_same_v<T, WaitForContinueInstruction>)
                return !value.text.empty() && !value.resumePointId.empty();
            else if constexpr (std::is_same_v<T, ShowTextSequenceInstruction>)
            {
                if (value.lines.empty() || value.resumePointId.empty())
                    return false;
                for (const auto& line : value.lines)
                {
                    if (line.text.empty()
                        || (line.kind != ScenarioTextKind::Narration
                            && line.kind != ScenarioTextKind::Dialogue)
                        || (line.kind == ScenarioTextKind::Dialogue && line.speaker.empty())
                        || (line.kind == ScenarioTextKind::Narration && !line.speaker.empty()))
                        return false;
                }
                return true;
            }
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
                    && value.scenarioVersion != 0
                    && validVariables(value.arguments);
            else
                return true;
        },
        instruction);
}
