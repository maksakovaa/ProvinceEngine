#include "Engine/Gameplay/Scenarios/ScriptExecutionContext.h"

#include <cstdlib>
#include <string>
#include <utility>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

void testTypedValuesAndCaseInsensitiveNames()
{
    VariableStore variables;

    require(variables.set("Score", 12.5));
    require(variables.set("PLAYER_NAME", std::string("Alex")));

    const auto* score = variables.find("SCORE");
    const auto* name = variables.find("player_name");

    require(score != nullptr);
    require(std::get<double>(*score) == 12.5);
    require(name != nullptr);
    require(std::get<std::string>(*name) == "Alex");
}

void testLookupShadowingOrder()
{
    VariableStore globals;
    VariableStore instance;
    VariableStore arguments;
    ScriptFrame frame(std::move(arguments));

    globals.set("value", 1.0);
    instance.set("value", 2.0);
    ScriptExecutionContext context(globals, instance, frame);
    context.assign(VariableScope::Local, "value", 4.0);
    require(std::get<double>(*context.find("value")) == 4.0);

    context.erase(VariableScope::Local, "value");
    require(std::get<double>(*context.find("value")) == 2.0);

    instance.erase("value");
    require(std::get<double>(*context.find("value")) == 1.0);
}

void testArgumentsShadowInstanceAndGlobal()
{
    VariableStore globals;
    VariableStore instance;
    VariableStore arguments;
    arguments.set("target", std::string("argument"));
    ScriptFrame frame(std::move(arguments));

    globals.set("target", std::string("global"));
    instance.set("target", std::string("instance"));

    ScriptExecutionContext context(globals, instance, frame);
    require(std::get<std::string>(*context.find("TARGET")) == "argument");
}

void testAssignmentsUseExplicitScope()
{
    VariableStore globals;
    VariableStore instance;
    ScriptFrame frame;
    ScriptExecutionContext context(globals, instance, frame);

    require(context.assign(VariableScope::Global, "score", 10.0));
    require(context.assign(VariableScope::Instance, "score", 20.0));
    require(context.assign(VariableScope::Local, "score", 30.0));

    require(std::get<double>(*globals.find("score")) == 10.0);
    require(std::get<double>(*instance.find("score")) == 20.0);
    require(std::get<double>(*frame.locals().find("score")) == 30.0);
    require(std::get<double>(*context.find("score")) == 30.0);
}

void testMissingAndEmptyNames()
{
    VariableStore globals;
    VariableStore instance;
    ScriptFrame frame;
    ScriptExecutionContext context(globals, instance, frame);

    require(context.find("missing") == nullptr);
    require(!context.assign(VariableScope::Global, "", 1.0));
    require(!context.erase(VariableScope::Instance, ""));
}
}

int main()
{
    testTypedValuesAndCaseInsensitiveNames();
    testLookupShadowingOrder();
    testArgumentsShadowInstanceAndGlobal();
    testAssignmentsUseExplicitScope();
    testMissingAndEmptyNames();
}
