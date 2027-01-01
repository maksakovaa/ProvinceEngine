#include "IntroScenario.h"

#include "../../Engine/Gameplay/Scenarios/ScenarioInstruction.h"

#include <stdexcept>

namespace
{
ScenarioTask introStart(ScriptExecutionContext)
{
    co_yield ShowTextSequenceInstruction{
        {
            {
                ScenarioTextKind::Narration,
                {},
                "На тихой улице незнакомец останавливается рядом."
            },
            {
                ScenarioTextKind::Dialogue,
                "Незнакомец",
                "Извините, вы не могли бы мне помочь?"
            },
            {
                ScenarioTextKind::Narration,
                {},
                "Он ждёт вашего ответа."
            }
        },
        "decision"
    };
}

ScenarioTask introDecision(ScriptExecutionContext)
{
    co_yield WaitForChoiceInstruction{"intro_choice", "after_choice"};
}

ScenarioTask introAfterChoice(ScriptExecutionContext context)
{
    const auto input = context.takeResumeInput();
    if (!input || input->reason != ScenarioResumeReason::PlayerChoice)
        throw std::runtime_error("Intro scenario resumed without a player choice");

    if (input->payload == "accept")
        co_yield ContinueInstruction{"accepted"};

    else if (input->payload == "decline")
        co_yield ContinueInstruction{"declined"};

    else
        throw std::runtime_error("Intro scenario received an unknown choice option");
}

ScenarioTask introAccepted(ScriptExecutionContext)
{
    co_yield CompleteInstruction{};
}

ScenarioTask introDeclined(ScriptExecutionContext)
{
    co_yield CompleteInstruction{};
}
}

void registerProvinceIntroScenarioFactories(ScenarioRegistry& registry)
{
    registry.registerFragmentFactory("province_intro", 1, "start", &introStart);
    registry.registerFragmentFactory("province_intro", 1, "decision", &introDecision);
    registry.registerFragmentFactory("province_intro", 1, "after_choice", &introAfterChoice);
    registry.registerFragmentFactory("province_intro", 1, "accepted", &introAccepted);
    registry.registerFragmentFactory("province_intro", 1, "declined", &introDeclined);
}
