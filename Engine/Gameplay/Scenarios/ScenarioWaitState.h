#pragma once

#include <cstdint>
#include <string>
#include <variant>

enum class ScenarioResumeReason
{
    PlayerChoice,
    PlayerContinue,
    GameTime,
    Event
};

// Data delivered to a resumed scenario. It remains in GameState until consumed.
struct ScenarioResumeInput
{
    ScenarioResumeReason reason = ScenarioResumeReason::Event;
    std::string payload;
};

// Persistent description of why an instance is suspended.
// These values are data-only and contain no scheduler/coroutine handles.
struct NoScenarioWait
{
};

struct PlayerChoiceWait
{
    std::string choiceSetId;
    std::string resumePointId;
};

struct ContinueWait
{
    std::string text;
    std::string resumePointId;
};

struct GameTimeWait
{
    // Absolute in-game minute, with day 1 minute 0 represented by zero.
    std::int64_t targetGameMinute = 0;
    std::string resumePointId;
};

struct EventWait
{
    std::string eventId;
    std::string resumePointId;
};

using ScenarioWaitState = std::variant<
    NoScenarioWait,
    PlayerChoiceWait,
    ContinueWait,
    GameTimeWait,
    EventWait>;
