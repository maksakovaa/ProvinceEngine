#pragma once

#include "ScenarioValidationRegressionAnalyzer.h"

#include <string>

class ScenarioValidationRegressionJsonExporter final
{
public:
    std::string exportReport(const ScenarioValidationRegressionReport& report) const;
};
