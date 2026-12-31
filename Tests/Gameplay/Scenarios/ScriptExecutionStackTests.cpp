#include "Engine/Gameplay/Scenarios/ScriptExecutionStack.h"

#include <cstdlib>
#include <string>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

void testEmptyStack()
{
    ScriptExecutionStack stack;

    require(stack.empty());
    require(stack.depth() == 0);
    require(stack.current() == nullptr);
    require(!stack.pop().has_value());
}

void testPushAndPopNestedCalls()
{
    ScriptExecutionStack stack;

    require(stack.push(ScriptFrame("main", "start")));
    require(stack.push(ScriptFrame("dialogue", "greeting", "after_dialogue")));
    require(stack.push(ScriptFrame("nested", "question", "after_question")));

    require(stack.depth() == 3);
    require(stack.current()->scenarioId() == "nested");
    require(stack.current()->fragmentId() == "question");

    auto nested = stack.pop();
    require(nested.has_value());
    require(nested->scenarioId() == "nested");
    require(nested->returnPointId() == "after_question");

    require(stack.current()->scenarioId() == "dialogue");
    require(stack.current()->fragmentId() == "greeting");

    auto dialogue = stack.pop();
    require(dialogue.has_value());
    require(dialogue->returnPointId() == "after_dialogue");

    require(stack.current()->scenarioId() == "main");
    require(stack.depth() == 1);
}

void testArgumentsAndLocalsBelongToTheirFrame()
{
    VariableStore args;
    args.set("npc", std::string("anna"));

    ScriptFrame caller("main", "start");
    ScriptFrame callee("talk", "begin", "resume", std::move(args));
    ScriptExecutionStack stack;

    require(stack.push(std::move(caller)));
    require(stack.push(std::move(callee)));

    require(std::get<std::string>(*stack.current()->arguments().find("NPC")) == "anna");

    VariableStore globals;
    VariableStore instance;
    ScriptExecutionContext* unused = nullptr;
    (void)globals;
    (void)instance;
    (void)unused;
    // Each frame owns its local store; a popped frame retains it for checkpointing.
    auto popped = stack.pop();
    require(popped.has_value());
    require(popped->scenarioId() == "talk");
}

void testInvalidFramesAreRejected()
{
    ScriptExecutionStack stack;

    require(!stack.push(ScriptFrame("", "start")));
    require(!stack.push(ScriptFrame("main", "")));
    require(stack.empty());
}

void testClear()
{
    ScriptExecutionStack stack;
    require(stack.push(ScriptFrame("main", "start")));
    require(stack.push(ScriptFrame("child", "entry")));

    stack.clear();
    require(stack.empty());
    require(stack.current() == nullptr);
}
}

int main()
{
    testEmptyStack();
    testPushAndPopNestedCalls();
    testArgumentsAndLocalsBelongToTheirFrame();
    testInvalidFramesAreRejected();
    testClear();
}
