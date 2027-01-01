#pragma once

#include "ScenarioValidationCiSummary.h"

#include <string>

class ScenarioValidationCiSummaryJsonExporter final
{
public:
    std::string exportSummary(const ScenarioValidationCiSummary& summary) const;
};
