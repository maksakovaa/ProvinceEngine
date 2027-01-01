#pragma once

#include "ScenarioValidationSuiteReport.h"

#include <string>

class ScenarioValidationSuiteJsonExporter final
{
public:
    // Produces a standalone diagnostic document, independent from save-game data.
    std::string exportReport(const ScenarioValidationSuiteReport& report) const;
};
