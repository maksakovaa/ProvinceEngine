#include "GameApplication.h"
#include "Scenarios/IntroScenario.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <iostream>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
bool configureProvinceContent(GameApplication& application)
{
    if (!application.configureScenarioContent(
            PROVINCE_SCENARIO_DEFINITION_FILE,
            [](ScenarioRegistry& registry)
            {
                registerProvinceIntroScenarioFactories(registry);
            }))
        return false;

    const auto choiceStatus = application.choiceRegistry().registerChoiceSet({
        "intro_choice",
        {
            {"accept", "Поговорить с незнакомцем", true, std::nullopt},
            {"decline", "Пройти мимо", true, std::nullopt}
        },
        "На тихой улице незнакомец обращается к вам. Как поступить?"
    });
    if (choiceStatus != ChoiceRegistrationStatus::Registered
        || !application.initializeScenarioContent())
        return false;

    std::vector<ScenarioTransitionSignal> signals;
    signals.push_back({
        "start",
        "decision",
        {{}, {}, {"", "", ""}}
    });
    signals.push_back({
        "decision",
        "after_choice",
        {{{"", "intro_choice", "accept"}}, {}}
    });
    signals.push_back({
        "decision",
        "after_choice",
        {{{"", "intro_choice", "decline"}}, {}}
    });

    return application.configureScenarioTestSignals(
        "province_intro", 1, std::move(signals));
}
}

int main(int argc, char* argv[])
{
    const bool validateScenarios =
        argc == 3 && std::string_view(argv[1]) == "--validate-scenarios";

    if (!validateScenarios
        && !(argc == 1
            || (argc == 3 && std::string_view(argv[1]) == "--save-dir")))
    {
        std::cerr << "Usage: ProvinceEngine [--save-dir <path>] "
                     "[--validate-scenarios <report.json>]\n";
        return 2;
    }

    std::filesystem::path saveDirectory;
    if (validateScenarios)
    {
        saveDirectory.clear();
    }
    else if (argc == 3)
    {
        saveDirectory = argv[2];
    }
    else
    {
        char* preferencePath = SDL_GetPrefPath("Province", "ProvinceEngine");
        if (preferencePath == nullptr)
        {
            std::cerr << "Could not determine the user save directory: "
                      << SDL_GetError() << '\n';
            return 1;
        }

        saveDirectory = preferencePath;
        SDL_free(preferencePath);
    }

    GameApplication application(std::move(saveDirectory));
    if (!configureProvinceContent(application))
    {
        std::cerr << "Could not configure Province scenario content\n";
        return 1;
    }

    if (validateScenarios)
    {
        if (!application.initializeScenarioContent())
        {
            std::cerr << "Scenario content initialization failed\n";
            return 1;
        }

        const std::filesystem::path reportPath = argv[2];
        const auto exported = application.exportScenarioValidationSuiteReport(reportPath);
        if (!exported.succeeded())
        {
            std::cerr << "Scenario validation report export failed: "
                      << exported.message << '\n';
            return 1;
        }

        ScenarioValidationSuiteReport report;
        const auto loaded = application.loadScenarioValidationSuiteReport(
            reportPath, report);
        if (!loaded.succeeded())
        {
            std::cerr << "Could not read generated scenario validation report\n";
            return 1;
        }

        std::cout << "Scenarios: " << report.scenarios.size()
                  << ", passed: " << report.passedCount
                  << ", partial: " << report.partialWaitingCount
                  << ", failed: "
                  << (report.invalidDefinitionCount + report.graphMismatchCount
                      + report.instructionBudgetExceededCount
                      + report.runtimeFailedCount + report.incompleteCoverageCount)
                  << '\n';

        return report.scenarios.empty()
                || report.passedCount != report.scenarios.size()
            ? 1 : 0;
    }

    if (!application.initialize())
        return 1;

    const auto started = application.startScenario(
        "province_intro_instance", "province_intro", 1, "start");
    if (!started.succeeded())
    {
        std::cerr << "Could not start the Province intro scenario\n";
        application.shutdown();
        return 1;
    }

    application.run();
    application.shutdown();

    return 0;
}
