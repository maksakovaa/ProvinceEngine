#pragma once

#include <string>

enum class GameStateIntegrityIssueType
{
    InvalidDayNumber,
    InvalidMinuteOfDay,
    CharacterStateInvalid,
    ActiveCharacterNotFound,
    ScenarioStateInvalid
};

struct GameStateIntegrityIssue
{
    GameStateIntegrityIssueType type;
    std::string path;
    std::string characterId;
    std::string valueId;
};
