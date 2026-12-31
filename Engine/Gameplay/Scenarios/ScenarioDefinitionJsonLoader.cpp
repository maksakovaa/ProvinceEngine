#include "ScenarioDefinitionJsonLoader.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <initializer_list>
#include <limits>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
using Json = nlohmann::json;

struct DecodeError
{
    std::string path;
    std::string message;
};

bool hasOnlyKeys(
    const Json& value,
    std::initializer_list<std::string_view> allowed)
{
    if (!value.is_object())
        return false;

    for (auto it = value.begin(); it != value.end(); ++it)
    {
        bool known = false;
        for (const auto key : allowed)
        {
            if (it.key() == key)
            {
                known = true;
                break;
            }
        }
        if (!known)
            return false;
    }
    return true;
}

bool readNonEmptyString(
    const Json& object,
    const char* key,
    std::string& output,
    const std::string& path,
    DecodeError& error)
{
    if (!object.contains(key) || !object.at(key).is_string())
    {
        error = {path + "." + key, "Expected a string"};
        return false;
    }

    output = object.at(key).get<std::string>();
    if (output.empty())
    {
        error = {path + "." + key, "Value must not be empty"};
        return false;
    }
    return true;
}

bool readVersion(
    const Json& object,
    std::uint32_t& output,
    const std::string& path,
    DecodeError& error)
{
    if (!object.contains("version") || !object.at("version").is_number_integer())
    {
        error = {path + ".version", "Expected a positive 32-bit integer"};
        return false;
    }

    const auto& value = object.at("version");
    if (value.is_number_unsigned())
    {
        const auto version = value.get<std::uint64_t>();
        if (version == 0 || version > std::numeric_limits<std::uint32_t>::max())
        {
            error = {path + ".version", "Version is outside the supported range"};
            return false;
        }
        output = static_cast<std::uint32_t>(version);
        return true;
    }

    const auto version = value.get<std::int64_t>();
    if (version <= 0
        || static_cast<std::uint64_t>(version)
            > std::numeric_limits<std::uint32_t>::max())
    {
        error = {path + ".version", "Version is outside the supported range"};
        return false;
    }

    output = static_cast<std::uint32_t>(version);
    return true;
}

bool decodeDefinition(
    const Json& input,
    ScenarioDefinition& output,
    const std::string& path,
    DecodeError& error)
{
    if (!hasOnlyKeys(input, {"id", "version", "fragments", "graph"})
        || !input.contains("fragments")
        || !input.at("fragments").is_array()
        || input.at("fragments").empty())
    {
        error = {path, "Scenario requires id, version and a non-empty fragments array"};
        return false;
    }

    if (!readNonEmptyString(input, "id", output.scenarioId, path, error)
        || !readVersion(input, output.version, path, error))
        return false;

    std::set<std::string> fragmentIds;
    std::size_t index = 0;
    for (const auto& fragment : input.at("fragments"))
    {
        const std::string fragmentPath =
            path + ".fragments[" + std::to_string(index) + "]";
        if (!fragment.is_string())
        {
            error = {fragmentPath, "Fragment ID must be a string"};
            return false;
        }

        auto fragmentId = fragment.get<std::string>();
        if (fragmentId.empty())
        {
            error = {fragmentPath, "Fragment ID must not be empty"};
            return false;
        }

        if (!fragmentIds.insert(fragmentId).second)
        {
            error = {fragmentPath, "Duplicate fragment ID in scenario"};
            return false;
        }

        output.fragmentIds.push_back(std::move(fragmentId));
        ++index;
    }

    if (input.contains("graph"))
    {
        const auto& rawGraph = input.at("graph");
        if (!hasOnlyKeys(rawGraph, {"entries", "transitions", "terminals"})
            || !rawGraph.contains("entries")
            || !rawGraph.at("entries").is_array()
            || rawGraph.at("entries").empty()
            || (rawGraph.contains("transitions")
                && !rawGraph.at("transitions").is_array())
            || (rawGraph.contains("terminals")
                && !rawGraph.at("terminals").is_array()))
        {
            error = {path + ".graph",
                "Graph requires non-empty entries and optional transitions/terminals arrays"};
            return false;
        }

        ScenarioGraphMetadata graph;
        const auto readIds = [&](const Json& values, const std::string& field,
                                 std::vector<std::string>& target)
        {
            std::set<std::string> unique;
            std::size_t itemIndex = 0;
            for (const auto& value : values)
            {
                const auto itemPath = path + ".graph." + field
                    + "[" + std::to_string(itemIndex++) + "]";
                if (!value.is_string() || value.get<std::string>().empty())
                {
                    error = {itemPath, "Expected a non-empty fragment ID"};
                    return false;
                }
                auto id = value.get<std::string>();
                if (!unique.insert(id).second)
                {
                    error = {itemPath, "Duplicate fragment ID"};
                    return false;
                }
                target.push_back(std::move(id));
            }
            return true;
        };

        if (!readIds(rawGraph.at("entries"), "entries", graph.entryFragmentIds))
            return false;
        if (rawGraph.contains("terminals")
            && !readIds(rawGraph.at("terminals"), "terminals", graph.terminalFragmentIds))
            return false;

        if (rawGraph.contains("transitions"))
        {
            std::set<std::pair<std::string, std::string>> uniqueEdges;
            std::size_t edgeIndex = 0;
            for (const auto& edge : rawGraph.at("transitions"))
            {
                const auto edgePath = path + ".graph.transitions["
                    + std::to_string(edgeIndex++) + "]";
                if (!hasOnlyKeys(edge, {"from", "to", "requiresSignal"}))
                {
                    error = {edgePath, "Transition contains unknown fields"};
                    return false;
                }
                ScenarioTransition transition;
                if (!readNonEmptyString(edge, "from", transition.fromFragmentId,
                                        edgePath, error)
                    || !readNonEmptyString(edge, "to", transition.toFragmentId,
                                           edgePath, error))
                    return false;
                if (edge.contains("requiresSignal"))
                {
                    if (!edge.at("requiresSignal").is_boolean())
                    {
                        error = {edgePath + ".requiresSignal", "Expected a boolean"};
                        return false;
                    }
                    transition.requiresSignal = edge.at("requiresSignal").get<bool>();
                }
                if (!uniqueEdges.emplace(transition.fromFragmentId,
                                         transition.toFragmentId).second)
                {
                    error = {edgePath, "Duplicate transition"};
                    return false;
                }
                graph.transitions.push_back(std::move(transition));
            }
        }
        output.graph = std::move(graph);
    }
    return true;
}
}

ScenarioDefinitionJsonLoadResult ScenarioDefinitionJsonLoader::load(
    std::string_view document,
    ScenarioRegistry& registry) const
{
    Json root;
    try
    {
        root = Json::parse(document.begin(), document.end());
    }
    catch (const Json::exception& exception)
    {
        return {ScenarioDefinitionJsonLoadStatus::InvalidJson, 0, "$", exception.what()};
    }

    if (!hasOnlyKeys(root, {"schemaVersion", "scenarios"})
        || !root.contains("schemaVersion")
        || !root.at("schemaVersion").is_number_integer()
        || !root.contains("scenarios")
        || !root.at("scenarios").is_array())
    {
        return {ScenarioDefinitionJsonLoadStatus::InvalidDocument, 0, "$",
                "Expected schemaVersion and scenarios fields"};
    }

    const auto& rawVersion = root.at("schemaVersion");
    const bool supportedVersion =
        rawVersion.is_number_unsigned()
            ? rawVersion.get<std::uint64_t>() == 1
            : rawVersion.is_number_integer()
                && rawVersion.get<std::int64_t>() == 1;
    if (!supportedVersion)
    {
        return {ScenarioDefinitionJsonLoadStatus::InvalidDocument, 0,
                "$.schemaVersion", "Unsupported scenario content schema version"};
    }

    std::vector<ScenarioDefinition> decoded;
    decoded.reserve(root.at("scenarios").size());
    std::set<std::pair<std::string, std::uint32_t>> scenarioKeys;

    std::size_t index = 0;
    for (const auto& rawScenario : root.at("scenarios"))
    {
        ScenarioDefinition definition;
        DecodeError error;
        const std::string path = "$.scenarios[" + std::to_string(index) + "]";
        if (!decodeDefinition(rawScenario, definition, path, error))
        {
            return {ScenarioDefinitionJsonLoadStatus::InvalidDocument, 0,
                    std::move(error.path), std::move(error.message)};
        }

        if (!scenarioKeys.emplace(definition.scenarioId, definition.version).second)
        {
            return {ScenarioDefinitionJsonLoadStatus::InvalidDocument, 0,
                    path + ".id", "Duplicate scenario ID and version in document"};
        }

        decoded.push_back(std::move(definition));
        ++index;
    }

    const auto registration = registry.registerScenarios(std::move(decoded));
    if (registration != ScenarioRegistrationStatus::Registered)
    {
        return {ScenarioDefinitionJsonLoadStatus::RegistrationConflict, 0,
                "$.scenarios", "One or more scenario definitions conflict with the registry"};
    }

    return {ScenarioDefinitionJsonLoadStatus::Loaded, index, {}, {}};
}
