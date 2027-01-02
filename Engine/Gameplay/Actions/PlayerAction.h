#pragma once

#include <string>
#include <variant>

// A player intent submitted by the presentation layer.
// Gameplay validates it before applying its effect.
struct SelectScenarioOptionAction
{
    std::string instanceId;
    std::string choiceSetId;
    std::string optionId;
};

struct ContinueScenarioAction
{
    std::string instanceId;
};

struct ExecuteGameServiceAction
{
    std::string serviceId;
};

using PlayerAction = std::variant<
    SelectScenarioOptionAction,
    ContinueScenarioAction,
    ExecuteGameServiceAction>;

enum class PlayerActionStatus
{
    Accepted,
    InvalidAction,
    ScenarioNotWaiting,
    ChoiceSetMismatch,
    InvalidOption,
    GameServiceNotFound
};

struct PlayerActionResult
{
    PlayerActionStatus status = PlayerActionStatus::InvalidAction;

    bool accepted() const noexcept
    {
        return status == PlayerActionStatus::Accepted;
    }
};
