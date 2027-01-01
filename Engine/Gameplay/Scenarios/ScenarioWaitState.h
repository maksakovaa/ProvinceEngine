#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <cstddef>

enum class ScenarioTextKind
{
    Narration,
    Dialogue
};

struct ScenarioTextLine
{
    ScenarioTextKind kind = ScenarioTextKind::Narration;
    std::string speaker;
    std::string text;
};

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
    std::vector<ScenarioTextLine> lines;
    std::size_t currentLineIndex = 0;
    std::string resumePointId;

    ContinueWait() = default;
    ContinueWait(std::string text, std::string resumePoint)
        : lines{{ScenarioTextKind::Narration, {}, std::move(text)}},
          resumePointId(std::move(resumePoint))
    {
    }

    ContinueWait(std::vector<ScenarioTextLine> textLines, std::string resumePoint)
        : lines(std::move(textLines)), resumePointId(std::move(resumePoint))
    {
    }

    const ScenarioTextLine* currentLine() const noexcept
    {
        return currentLineIndex < lines.size() ? &lines[currentLineIndex] : nullptr;
    }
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
