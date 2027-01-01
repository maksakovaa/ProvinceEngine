#pragma once

#include "ScenarioValidationHistory.h"

#include <string>

class ScenarioValidationHistoryJsonExporter final
{
public:
    std::string exportHistory(const ScenarioValidationHistory& history) const;
};
