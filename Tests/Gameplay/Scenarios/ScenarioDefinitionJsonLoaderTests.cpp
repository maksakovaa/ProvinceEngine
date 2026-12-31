#include "Engine/Gameplay/Scenarios/ScenarioDefinitionJsonLoader.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace
{
ScenarioTask createTestFragment(ScriptExecutionContext)
{
    co_return;
}

void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

void testLoadsDefinitionsAndKeepsFactoriesSeparate()
{
    const std::string document = R"json(
    {
      "schemaVersion": 1,
      "scenarios": [
        {"id": "intro", "version": 1, "fragments": ["start", "meet", "finish"]},
        {"id": "intro", "version": 2, "fragments": ["start", "alternate"]}
      ]
    })json";

    ScenarioRegistry registry;
    const auto result = ScenarioDefinitionJsonLoader{}.load(document, registry);
    require(result.succeeded() && result.loadedCount == 2, "load scenario definitions");

    const auto* first = registry.find("intro", 1);
    const auto* second = registry.find("intro", 2);
    require(first && first->fragmentIds.size() == 3, "register first version");
    require(second && second->fragmentIds[1] == "alternate", "register second version");
    require(registry.factoryCount() == 0, "JSON does not register executable factories");
    require(registry.registerFragmentFactory(
                "intro", 1, "start", &createTestFragment)
                == ScenarioFragmentRegistrationStatus::Registered,
            "register C++ factory for JSON-declared fragment");
    require(registry.hasFactory("intro", 1, "start"),
            "factory is linked to declared fragment");
}

void testRejectsMalformedJsonAndUnsupportedSchema()
{
    ScenarioRegistry registry;
    auto result = ScenarioDefinitionJsonLoader{}.load("{", registry);
    require(result.status == ScenarioDefinitionJsonLoadStatus::InvalidJson,
            "malformed JSON rejected");

    result = ScenarioDefinitionJsonLoader{}.load(
        R"({"schemaVersion":2,"scenarios":[]})", registry);
    require(result.status == ScenarioDefinitionJsonLoadStatus::InvalidDocument,
            "unsupported schema version rejected");
    require(registry.empty(), "registry remains empty");
}

void testRejectsInvalidDefinitionsAndUnknownFields()
{
    ScenarioRegistry registry;
    auto result = ScenarioDefinitionJsonLoader{}.load(
        R"({"schemaVersion":1,"scenarios":[{"id":"intro","version":1,"fragments":[]}]})",
        registry);
    require(result.status == ScenarioDefinitionJsonLoadStatus::InvalidDocument,
            "empty fragments rejected");

    result = ScenarioDefinitionJsonLoader{}.load(
        R"({"schemaVersion":1,"scenarios":[{"id":"intro","version":1,"fragments":["start","start"]}]})",
        registry);
    require(result.status == ScenarioDefinitionJsonLoadStatus::InvalidDocument,
            "duplicate fragments rejected");

    result = ScenarioDefinitionJsonLoader{}.load(
        R"({"schemaVersion":1,"scenarios":[{"id":"intro","version":1,"fragments":["start"],"code":"..."}]})",
        registry);
    require(result.status == ScenarioDefinitionJsonLoadStatus::InvalidDocument,
            "unknown fields rejected");
    require(registry.empty(), "invalid documents do not mutate registry");
}

void testRejectsInvalidVersionsAndDuplicateScenarioKeys()
{
    ScenarioRegistry registry;
    auto result = ScenarioDefinitionJsonLoader{}.load(
        R"({"schemaVersion":1,"scenarios":[{"id":"intro","version":0,"fragments":["start"]}]})",
        registry);
    require(result.status == ScenarioDefinitionJsonLoadStatus::InvalidDocument,
            "zero version rejected");

    result = ScenarioDefinitionJsonLoader{}.load(
        R"({"schemaVersion":1,"scenarios":[{"id":"intro","version":1,"fragments":["start"]},{"id":"intro","version":1,"fragments":["other"]}]})",
        registry);
    require(result.status == ScenarioDefinitionJsonLoadStatus::InvalidDocument,
            "duplicate scenario version rejected");
    require(registry.empty(), "duplicate definitions do not mutate registry");
}


void testLoadsOptionalGraphMetadata()
{
    const std::string document = R"json(
    {
      "schemaVersion": 1,
      "scenarios": [{
        "id": "intro",
        "version": 1,
        "fragments": ["start", "finish"],
        "graph": {
          "entries": ["start"],
          "transitions": [{"from": "start", "to": "finish"}],
          "terminals": ["finish"]
        }
      }]
    })json";

    ScenarioRegistry registry;
    const auto result = ScenarioDefinitionJsonLoader{}.load(document, registry);
    require(result.succeeded(), "load graph metadata");
    const auto* definition = registry.find("intro", 1);
    require(definition && definition->graph.has_value(), "graph metadata retained");
    require(definition->graph->entryFragmentIds.size() == 1
                && definition->graph->entryFragmentIds.front() == "start",
            "entry fragment parsed");
    require(definition->graph->transitions.size() == 1
                && definition->graph->transitions.front().toFragmentId == "finish",
            "transition parsed");
    require(definition->graph->terminalFragmentIds.size() == 1,
            "terminal fragment parsed");
}

void testLoadsRequiredSignalTransitionMetadata()
{
    ScenarioRegistry registry;
    const auto result = ScenarioDefinitionJsonLoader{}.load(
        R"({"schemaVersion":1,"scenarios":[{"id":"intro","version":1,"fragments":["start","finish"],"graph":{"entries":["start"],"transitions":[{"from":"start","to":"finish","requiresSignal":true}],"terminals":["finish"]}}]})",
        registry);
    require(result.succeeded(), "load required signal metadata");
    const auto* definition = registry.find("intro", 1);
    require(definition && definition->graph, "graph metadata exists");
    require(definition->graph->transitions.front().requiresSignal,
            "requiresSignal is retained");
}

void testRejectsNonBooleanRequiredSignalMetadata()
{
    ScenarioRegistry registry;
    const auto result = ScenarioDefinitionJsonLoader{}.load(
        R"({"schemaVersion":1,"scenarios":[{"id":"intro","version":1,"fragments":["start","finish"],"graph":{"entries":["start"],"transitions":[{"from":"start","to":"finish","requiresSignal":"yes"}]}}]})",
        registry);
    require(result.status == ScenarioDefinitionJsonLoadStatus::InvalidDocument,
            "non-boolean requiresSignal rejected");
    require(registry.empty(), "invalid signal metadata does not mutate registry");
}

void testRejectsMalformedGraphMetadataAtomically()
{
    ScenarioRegistry registry;
    const auto result = ScenarioDefinitionJsonLoader{}.load(
        R"({"schemaVersion":1,"scenarios":[{"id":"intro","version":1,"fragments":["start"],"graph":{"entries":[]}}]})",
        registry);
    require(result.status == ScenarioDefinitionJsonLoadStatus::InvalidDocument,
            "empty graph entries rejected");
    require(registry.empty(), "invalid graph metadata does not mutate registry");
}

void testRegistrationIsAtomicOnConflict()
{
    ScenarioRegistry registry;
    require(registry.registerScenario({"existing", 1, {"start"}})
                == ScenarioRegistrationStatus::Registered,
            "register existing scenario");

    const auto result = ScenarioDefinitionJsonLoader{}.load(
        R"({"schemaVersion":1,"scenarios":[{"id":"new","version":1,"fragments":["start"]},{"id":"existing","version":1,"fragments":["other"]}]})",
        registry);
    require(result.status == ScenarioDefinitionJsonLoadStatus::RegistrationConflict,
            "existing scenario conflict reported");
    require(registry.size() == 1 && registry.find("existing", 1)
                && !registry.find("new", 1),
            "no partial registration on conflict");
}
}

int main()
{
    testLoadsDefinitionsAndKeepsFactoriesSeparate();
    testRejectsMalformedJsonAndUnsupportedSchema();
    testRejectsInvalidDefinitionsAndUnknownFields();
    testRejectsInvalidVersionsAndDuplicateScenarioKeys();
    testLoadsOptionalGraphMetadata();
    testLoadsRequiredSignalTransitionMetadata();
    testRejectsNonBooleanRequiredSignalMetadata();
    testRejectsMalformedGraphMetadataAtomically();
    testRegistrationIsAtomicOnConflict();
    std::cout << "All ScenarioDefinitionJsonLoader tests passed.\n";
    return 0;
}
