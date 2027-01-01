#include "ChoiceSetJsonLoader.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdint>
#include <initializer_list>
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

bool readRequiredString(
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

bool decodeCondition(
    const Json& input,
    ChoiceCondition& output,
    const std::string& path,
    std::size_t depth,
    std::size_t& nodeCount,
    DecodeError& error)
{
    if (depth > ChoiceConditionLimits::MaxDepth
        || ++nodeCount > ChoiceConditionLimits::MaxNodes)
    {
        error = {path, "Condition tree exceeds configured limits"};
        return false;
    }

    if (!input.is_object() || !input.contains("type")
        || !input.at("type").is_string())
    {
        error = {path, "Condition must be an object with a string type"};
        return false;
    }

    const auto type = input.at("type").get<std::string>();
    if (type == "numeric")
    {
        if (!hasOnlyKeys(input, {"type", "id", "op", "value"}))
        {
            error = {path, "Unknown or invalid numeric condition field"};
            return false;
        }

        std::string op;
        if (!readRequiredString(input, "id", output.valueId, path, error)
            || !readRequiredString(input, "op", op, path, error))
            return false;

        if (!input.contains("value") || !input.at("value").is_number())
        {
            error = {path + ".value", "Expected a finite number"};
            return false;
        }

        output.kind = ChoiceConditionKind::NumericComparison;
        output.number = input.at("value").get<double>();
        if (!std::isfinite(output.number))
        {
            error = {path + ".value", "Number must be finite"};
            return false;
        }

        if (op == "eq") output.comparison = ChoiceNumericComparison::Equal;
        else if (op == "ne") output.comparison = ChoiceNumericComparison::NotEqual;
        else if (op == "lt") output.comparison = ChoiceNumericComparison::Less;
        else if (op == "le") output.comparison = ChoiceNumericComparison::LessOrEqual;
        else if (op == "gt") output.comparison = ChoiceNumericComparison::Greater;
        else if (op == "ge") output.comparison = ChoiceNumericComparison::GreaterOrEqual;
        else
        {
            error = {path + ".op", "Unknown numeric comparison operator"};
            return false;
        }
        return true;
    }

    if (type == "flag")
    {
        if (!hasOnlyKeys(input, {"type", "id", "equals"}))
        {
            error = {path, "Unknown or invalid flag condition field"};
            return false;
        }

        if (!readRequiredString(input, "id", output.valueId, path, error))
            return false;
        if (!input.contains("equals") || !input.at("equals").is_boolean())
        {
            error = {path + ".equals", "Expected a boolean"};
            return false;
        }

        output.kind = ChoiceConditionKind::Flag;
        output.expectedFlag = input.at("equals").get<bool>();
        return true;
    }

    if (type == "all" || type == "any")
    {
        if (!hasOnlyKeys(input, {"type", "conditions"})
            || !input.contains("conditions") || !input.at("conditions").is_array()
            || input.at("conditions").empty())
        {
            error = {path, "Logical condition requires a non-empty conditions array"};
            return false;
        }

        output.kind = type == "all"
            ? ChoiceConditionKind::All : ChoiceConditionKind::Any;
        std::size_t index = 0;
        for (const auto& rawChild : input.at("conditions"))
        {
            ChoiceCondition child;
            if (!decodeCondition(rawChild, child,
                    path + ".conditions[" + std::to_string(index) + "]",
                    depth + 1, nodeCount, error))
                return false;
            output.children.push_back(std::move(child));
            ++index;
        }
        return true;
    }

    if (type == "not")
    {
        if (!hasOnlyKeys(input, {"type", "condition"})
            || !input.contains("condition"))
        {
            error = {path, "Not condition requires one condition field"};
            return false;
        }

        ChoiceCondition child;
        if (!decodeCondition(input.at("condition"), child,
                path + ".condition", depth + 1, nodeCount, error))
            return false;
        output.kind = ChoiceConditionKind::Not;
        output.children.push_back(std::move(child));
        return true;
    }

    error = {path + ".type", "Unknown condition type"};
    return false;
}

bool decodeChoiceSet(
    const Json& input,
    ChoiceSet& output,
    const std::string& path,
    DecodeError& error)
{
    if (!hasOnlyKeys(input, {"id", "prompt", "options"})
        || !input.contains("options") || !input.at("options").is_array()
        || input.at("options").empty())
    {
        error = {path, "Choice set requires id and a non-empty options array"};
        return false;
    }

    if (!readRequiredString(input, "id", output.choiceSetId, path, error))
        return false;

    if (input.contains("prompt"))
    {
        if (!input.at("prompt").is_string())
        {
            error = {path + ".prompt", "Expected a string"};
            return false;
        }
        output.prompt = input.at("prompt").get<std::string>();
    }

    std::set<std::string> optionIds;
    std::size_t index = 0;
    for (const auto& rawOption : input.at("options"))
    {
        const std::string optionPath =
            path + ".options[" + std::to_string(index) + "]";
        if (!hasOnlyKeys(rawOption, {"id", "text", "enabled", "condition"}))
        {
            error = {optionPath, "Option contains unknown fields or is not an object"};
            return false;
        }

        ChoiceOption option;
        if (!readRequiredString(rawOption, "id", option.optionId, optionPath, error)
            || !readRequiredString(rawOption, "text", option.text, optionPath, error))
            return false;

        if (!optionIds.insert(option.optionId).second)
        {
            error = {optionPath + ".id", "Duplicate option ID in choice set"};
            return false;
        }

        if (rawOption.contains("enabled"))
        {
            if (!rawOption.at("enabled").is_boolean())
            {
                error = {optionPath + ".enabled", "Expected a boolean"};
                return false;
            }
            option.enabled = rawOption.at("enabled").get<bool>();
        }

        if (rawOption.contains("condition"))
        {
            ChoiceCondition condition;
            std::size_t nodeCount = 0;
            if (!decodeCondition(rawOption.at("condition"), condition,
                    optionPath + ".condition", 1, nodeCount, error))
                return false;
            if (!isValidChoiceCondition(condition))
            {
                error = {optionPath + ".condition", "Condition tree is invalid"};
                return false;
            }
            option.condition = std::move(condition);
        }

        output.options.push_back(std::move(option));
        ++index;
    }
    return true;
}
}

ChoiceSetJsonLoadResult ChoiceSetJsonLoader::load(
    std::string_view document,
    ChoiceRegistry& registry) const
{
    Json root;
    try
    {
        root = Json::parse(document.begin(), document.end());
    }
    catch (const Json::exception& exception)
    {
        return {ChoiceSetJsonLoadStatus::InvalidJson, 0, "$", exception.what()};
    }

    if (!hasOnlyKeys(root, {"schemaVersion", "choiceSets"})
        || !root.contains("schemaVersion")
        || !root.at("schemaVersion").is_number_integer()
        || !root.contains("choiceSets")
        || !root.at("choiceSets").is_array())
    {
        return {ChoiceSetJsonLoadStatus::InvalidDocument, 0, "$",
                "Expected schemaVersion and choiceSets fields"};
    }

    const auto& rawVersion = root.at("schemaVersion");
    const bool supportedVersion =
        rawVersion.is_number_unsigned()
            ? rawVersion.get<std::uint64_t>() == 1
            : rawVersion.is_number_integer()
                && rawVersion.get<std::int64_t>() == 1;
    if (!supportedVersion)
    {
        return {ChoiceSetJsonLoadStatus::InvalidDocument, 0,
                "$.schemaVersion", "Unsupported choice content schema version"};
    }

    std::vector<ChoiceSet> decoded;
    decoded.reserve(root.at("choiceSets").size());
    std::set<std::string> setIds;

    std::size_t index = 0;
    for (const auto& rawSet : root.at("choiceSets"))
    {
        ChoiceSet choiceSet;
        DecodeError error;
        const std::string path = "$.choiceSets[" + std::to_string(index) + "]";
        if (!decodeChoiceSet(rawSet, choiceSet, path, error))
        {
            return {ChoiceSetJsonLoadStatus::InvalidDocument, 0,
                    std::move(error.path), std::move(error.message)};
        }

        if (!setIds.insert(choiceSet.choiceSetId).second)
        {
            return {ChoiceSetJsonLoadStatus::InvalidDocument, 0,
                    path + ".id", "Duplicate choice set ID in document"};
        }

        decoded.push_back(std::move(choiceSet));
        ++index;
    }

    const auto registration = registry.registerChoiceSets(std::move(decoded));
    if (registration != ChoiceRegistrationStatus::Registered)
    {
        return {ChoiceSetJsonLoadStatus::RegistrationConflict, 0,
                "$.choiceSets", "One or more choice sets conflict with the registry"};
    }

    return {ChoiceSetJsonLoadStatus::Loaded, index, {}, {}};
}
