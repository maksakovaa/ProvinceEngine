#include "Engine/Gameplay/Scenarios/ScenarioInstruction.h"

#include <cstdlib>
#include <limits>
#include <string>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

void testContinueAndWaitInstructions()
{
    require(isValidScenarioInstruction(ContinueInstruction{"next"}));
    require(!isValidScenarioInstruction(ContinueInstruction{}));

    require(isValidScenarioInstruction(
        WaitForChoiceInstruction{"choices", "after_choice"}));
    require(!isValidScenarioInstruction(
        WaitForChoiceInstruction{"", "after_choice"}));

    require(isValidScenarioInstruction(
        WaitForContinueInstruction{"The stranger speaks.", "after_line"}));
    require(isValidScenarioInstruction(ShowTextSequenceInstruction{
        {
            {ScenarioTextKind::Narration, {}, "The room is quiet."},
            {ScenarioTextKind::Dialogue, "Anna", "Hello."}
        },
        "after_text"
    }));
    require(!isValidScenarioInstruction(ShowTextSequenceInstruction{{}, "after_text"}));
    require(!isValidScenarioInstruction(ShowTextSequenceInstruction{
        {{ScenarioTextKind::Dialogue, {}, "Hello."}}, "after_text"}));
    require(!isValidScenarioInstruction(
        WaitForContinueInstruction{"", "after_line"}));
    require(!isValidScenarioInstruction(
        WaitForContinueInstruction{"Text", ""}));

    require(isValidScenarioInstruction(
        WaitForGameTimeInstruction{1440, "after_time"}));
    require(!isValidScenarioInstruction(
        WaitForGameTimeInstruction{-1, "after_time"}));
    require(!isValidScenarioInstruction(
        WaitForGameTimeInstruction{10, ""}));

    require(isValidScenarioInstruction(
        WaitForEventInstruction{"door_opened", "after_event"}));
    require(!isValidScenarioInstruction(
        WaitForEventInstruction{"door_opened", ""}));
}

void testCallInstructionCarriesArgumentsAndContinuation()
{
    VariableStore arguments;
    require(arguments.set("count", 3.0));
    require(arguments.set("target", std::string("npc_1")));

    require(isValidScenarioInstruction(
        CallInstruction{"side_story", "start", "after_call", arguments}));
    require(!isValidScenarioInstruction(
        CallInstruction{"side_story", "start", "", arguments}));
    require(!isValidScenarioInstruction(
        CallInstruction{"", "start", "after_call", arguments}));
}

void testCallRejectsNonFiniteArguments()
{
    VariableStore arguments;
    require(arguments.set("invalid", std::numeric_limits<double>::infinity()));

    require(!isValidScenarioInstruction(
        CallInstruction{"side_story", "start", "after_call", arguments}));
}

void testTerminalInstructionsAreValid()
{
    require(isValidScenarioInstruction(ReturnInstruction{}));
    require(isValidScenarioInstruction(CompleteInstruction{}));
}

void testInstructionIsAClosedTypedSet()
{
    const ScenarioInstruction instruction = WaitForEventInstruction{
        "signal", "resume"};

    require(std::holds_alternative<WaitForEventInstruction>(instruction));
    require(std::get<WaitForEventInstruction>(instruction).eventId == "signal");
}
}

int main()
{
    testContinueAndWaitInstructions();
    testCallInstructionCarriesArgumentsAndContinuation();
    testCallRejectsNonFiniteArguments();
    testTerminalInstructionsAreValid();
    testInstructionIsAClosedTypedSet();
}
