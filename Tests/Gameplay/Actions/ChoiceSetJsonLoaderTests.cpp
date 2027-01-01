#include "Engine/Gameplay/Actions/ChoiceSetJsonLoader.h"

#include <cstdlib>
#include <iostream>
#include <string>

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

void testLoadsChoiceSetsAndNestedConditions()
{
    const std::string document = R"json(
    {
      "schemaVersion": 1,
      "choiceSets": [
        {
          "id": "door",
          "options": [
            {"id": "open", "text": "Open",
             "condition": {"type": "numeric", "id": "character/player/attributes/strength", "op": "ge", "value": 5}},
            {"id": "leave", "text": "Leave", "enabled": true,
             "condition": {"type": "all", "conditions": [
               {"type": "flag", "id": "world/location/hall", "equals": true},
               {"type": "not", "condition": {"type": "numeric", "id": "time/minute_of_day", "op": "lt", "value": 10}}
             ]}},
            {"id": "wait", "text": "Wait",
             "condition": {"type": "any", "conditions": [
               {"type": "flag", "id": "character/player/rest/sleeping", "equals": true},
               {"type": "numeric", "id": "time/day_number", "op": "gt", "value": 1}
             ]}}
          ]
        }
      ]
    })json";

    ChoiceRegistry registry;
    const auto result = ChoiceSetJsonLoader{}.load(document, registry);
    require(result.succeeded() && result.loadedCount == 1, "load valid document");
    const auto* set = registry.find("door");
    require(set && set->options.size() == 3, "register decoded set");
    require(set->options[0].condition.has_value(), "decode numeric condition");
    require(set->options[0].condition->comparison == ChoiceNumericComparison::GreaterOrEqual,
            "decode numeric operator");
    require(set->options[1].condition->kind == ChoiceConditionKind::All,
            "decode all condition");
    require(set->options[1].condition->children[1].kind == ChoiceConditionKind::Not,
            "decode nested not condition");
    require(set->options[2].condition->kind == ChoiceConditionKind::Any,
            "decode any condition");
}

void testLoadsDefaultsForOptionalFields()
{
    ChoiceRegistry registry;
    const auto result = ChoiceSetJsonLoader{}.load(
        R"({"schemaVersion":1,"choiceSets":[{"id":"menu","prompt":"Welcome","options":[{"id":"start","text":"Start"}]}]})",
        registry);
    const auto* option = registry.findOption("menu", "start");
    const auto* set = registry.find("menu");
    require(result.succeeded() && option && option->enabled
                && !option->condition.has_value() && set
                && set->prompt == "Welcome",
            "optional prompt and option fields are loaded");

    ChoiceRegistry legacyRegistry;
    const auto legacyResult = ChoiceSetJsonLoader{}.load(
        R"({"schemaVersion":1,"choiceSets":[{"id":"legacy","options":[{"id":"continue","text":"Continue"}]}]})",
        legacyRegistry);
    const auto* legacySet = legacyRegistry.find("legacy");
    require(legacyResult.succeeded() && legacySet && legacySet->prompt.empty(),
            "prompt remains optional for existing content");
}

void testRejectsMalformedJsonAndUnsupportedVersion()
{
    ChoiceRegistry registry;
    auto result = ChoiceSetJsonLoader{}.load("{", registry);
    require(result.status == ChoiceSetJsonLoadStatus::InvalidJson,
            "malformed JSON rejected");

    result = ChoiceSetJsonLoader{}.load(
        R"({"schemaVersion":2,"choiceSets":[]})", registry);
    require(result.status == ChoiceSetJsonLoadStatus::InvalidDocument,
            "unsupported schema version rejected");
    require(registry.size() == 0, "registry unchanged");
}

void testRejectsUnknownFieldsAndInvalidConditions()
{
    ChoiceRegistry registry;
    auto result = ChoiceSetJsonLoader{}.load(
        R"({"schemaVersion":1,"choiceSets":[],"extra":true})", registry);
    require(result.status == ChoiceSetJsonLoadStatus::InvalidDocument,
            "unknown root field rejected");

    result = ChoiceSetJsonLoader{}.load(
        R"({"schemaVersion":1,"choiceSets":[{"id":"x","options":[{"id":"a","text":"A","condition":{"type":"numeric","id":"score","op":"approx","value":2}}]}]})",
        registry);
    require(result.status == ChoiceSetJsonLoadStatus::InvalidDocument,
            "invalid condition operator rejected");
    require(registry.size() == 0, "registry unchanged after invalid condition");
}

void testRejectsDuplicateIds()
{
    ChoiceRegistry registry;
    auto result = ChoiceSetJsonLoader{}.load(
        R"({"schemaVersion":1,"choiceSets":[{"id":"x","options":[{"id":"a","text":"A"},{"id":"a","text":"Again"}]}]})",
        registry);
    require(result.status == ChoiceSetJsonLoadStatus::InvalidDocument,
            "duplicate option IDs rejected");

    result = ChoiceSetJsonLoader{}.load(
        R"({"schemaVersion":1,"choiceSets":[{"id":"x","options":[{"id":"a","text":"A"}]},{"id":"x","options":[{"id":"b","text":"B"}]}]})",
        registry);
    require(result.status == ChoiceSetJsonLoadStatus::InvalidDocument,
            "duplicate choice set IDs rejected");
    require(registry.size() == 0, "registry unchanged after duplicates");
}

void testRegistrationIsAtomicOnConflict()
{
    ChoiceRegistry registry;
    require(registry.registerChoiceSet({"existing", {{"old", "Old"}}})
                == ChoiceRegistrationStatus::Registered,
            "register pre-existing set");

    const auto result = ChoiceSetJsonLoader{}.load(
        R"({"schemaVersion":1,"choiceSets":[{"id":"new","options":[{"id":"a","text":"A"}]},{"id":"existing","options":[{"id":"b","text":"B"}]}]})",
        registry);
    require(result.status == ChoiceSetJsonLoadStatus::RegistrationConflict,
            "existing ID conflict reported");
    require(registry.size() == 1 && registry.contains("existing")
                && !registry.contains("new"),
            "no partial registration on conflict");
}
}

int main()
{
    testLoadsChoiceSetsAndNestedConditions();
    testLoadsDefaultsForOptionalFields();
    testRejectsMalformedJsonAndUnsupportedVersion();
    testRejectsUnknownFieldsAndInvalidConditions();
    testRejectsDuplicateIds();
    testRegistrationIsAtomicOnConflict();
    std::cout << "All ChoiceSetJsonLoader tests passed.\n";
    return 0;
}
