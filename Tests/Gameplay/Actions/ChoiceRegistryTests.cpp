#include "Engine/Gameplay/Actions/ChoiceRegistry.h"

#include <cstdlib>
#include <iostream>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

void testRegistersAndFindsChoiceSet()
{
    ChoiceRegistry registry;
    require(registry.registerChoiceSet({
                "dialogue",
                {{"accept", "Accept"}, {"decline", "Decline"}}})
                == ChoiceRegistrationStatus::Registered,
            "register valid choice set");
    require(registry.size() == 1, "choice set count");
    require(registry.find("dialogue") != nullptr,
            "find registered choice set");
    const auto* option = registry.findOption("dialogue", "accept");
    require(option && option->text == "Accept" && option->enabled,
            "find option data");
}

void testRejectsInvalidAndDuplicateChoiceSets()
{
    ChoiceRegistry registry;
    require(registry.registerChoiceSet({"", {{"a", "A"}}})
                == ChoiceRegistrationStatus::InvalidChoiceSet,
            "reject empty choice set ID");
    require(registry.registerChoiceSet({"empty", {}})
                == ChoiceRegistrationStatus::InvalidChoiceSet,
            "reject empty options");
    require(registry.registerChoiceSet({
                "duplicate-options", {{"same", "One"}, {"same", "Two"}}})
                == ChoiceRegistrationStatus::InvalidChoiceSet,
            "reject duplicate option IDs");
    require(registry.registerChoiceSet({
                "missing-text", {{"option", ""}}})
                == ChoiceRegistrationStatus::InvalidChoiceSet,
            "reject option without text");
    ChoiceCondition invalidCondition;
    invalidCondition.kind = ChoiceConditionKind::Not;
    require(registry.registerChoiceSet({
                "invalid-condition",
                {{"option", "Option", true, invalidCondition}}})
                == ChoiceRegistrationStatus::InvalidChoiceSet,
            "reject malformed condition tree");
    require(registry.registerChoiceSet({
                "valid", {{"one", "One"}}})
                == ChoiceRegistrationStatus::Registered,
            "register first valid definition");
    require(registry.registerChoiceSet({
                "valid", {{"two", "Two"}}})
                == ChoiceRegistrationStatus::AlreadyRegistered,
            "reject duplicate choice set ID");
}

void testUnknownOptionIsNotFound()
{
    ChoiceRegistry registry;
    registry.registerChoiceSet({"menu", {{"start", "Start"}}});
    require(registry.findOption("menu", "missing") == nullptr,
            "unknown option returns null");
    require(registry.findOption("missing-menu", "start") == nullptr,
            "unknown choice set returns null");
}
}

int main()
{
    testRegistersAndFindsChoiceSet();
    testRejectsInvalidAndDuplicateChoiceSets();
    testUnknownOptionIsNotFound();
    std::cout << "All ChoiceRegistry tests passed.\\n";
    return 0;
}
