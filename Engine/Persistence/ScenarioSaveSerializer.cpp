#include "ScenarioSaveSerializer.h"

#include "../Gameplay/Scenarios/ScenarioInstanceState.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
using Json = nlohmann::json;

bool fail(SaveError& error, const std::string& path, const char* message)
{
    error = {
        SaveErrorCode::SectionDeserializationFailed,
        "scenarios",
        path,
        message
    };
    return false;
}

bool encodeVariables(const VariableStore& variables, Json& output)
{
    output = Json::object();

    for (const auto& [name, value] : variables.values())
    {
        Json encoded;
        if (const auto* number = std::get_if<double>(&value))
        {
            if (!std::isfinite(*number))
                return false;

            encoded = {
                {"type", "number"},
                {"value", *number}
            };
        }
        else
        {
            encoded = {
                {"type", "string"},
                {"value", std::get<std::string>(value)}
            };
        }

        output[name] = std::move(encoded);
    }

    return true;
}

bool decodeVariables(
    const Json& input,
    VariableStore& output,
    const std::string& path,
    SaveError& error)
{
    if (!input.is_object())
        return fail(error, path, "Expected variable store to be an object");

    VariableStore decoded;

    for (auto it = input.begin(); it != input.end(); ++it)
    {
        if (it.key().empty() || !it.value().is_object()
            || !it.value().contains("type") || !it.value().at("type").is_string()
            || !it.value().contains("value"))
            return fail(error, path + "." + it.key(), "Invalid variable entry");

        const auto type = it.value().at("type").get<std::string>();
        const auto& rawValue = it.value().at("value");

        if (type == "number")
        {
            if (!rawValue.is_number())
                return fail(error, path + "." + it.key(), "Expected numeric variable value");

            const double number = rawValue.get<double>();
            if (!std::isfinite(number))
                return fail(error, path + "." + it.key(), "Variable number must be finite");

            decoded.set(it.key(), number);
        }
        else if (type == "string")
        {
            if (!rawValue.is_string())
                return fail(error, path + "." + it.key(), "Expected string variable value");

            decoded.set(it.key(), rawValue.get<std::string>());
        }
        else
        {
            return fail(error, path + "." + it.key(), "Unknown variable type");
        }
    }

    output = std::move(decoded);
    return true;
}

bool encodeFrame(const ScriptFrame& frame, Json& output)
{
    Json arguments;
    Json locals;

    if (!encodeVariables(frame.arguments(), arguments)
        || !encodeVariables(frame.locals(), locals))
        return false;

    output = {
        {"scenarioId", frame.scenarioId()},
        {"scenarioVersion", frame.scenarioVersion()},
        {"fragmentId", frame.fragmentId()},
        {"returnPointId", frame.returnPointId()},
        {"arguments", std::move(arguments)},
        {"locals", std::move(locals)}
    };
    return true;
}

bool decodeFrame(
    const Json& input,
    ScriptFrame& output,
    const std::string& path,
    SaveError& error)
{
    if (!input.is_object()
        || !input.contains("scenarioId") || !input.at("scenarioId").is_string()
        || !input.contains("fragmentId") || !input.at("fragmentId").is_string()
        || (input.contains("scenarioVersion")
            && !(input.at("scenarioVersion").is_number_integer()
                 || input.at("scenarioVersion").is_number_unsigned()))
        || !input.contains("returnPointId") || !input.at("returnPointId").is_string()
        || !input.contains("arguments") || !input.contains("locals"))
        return fail(error, path, "Invalid execution frame");

    std::uint32_t scenarioVersion = 1;
    if (input.contains("scenarioVersion"))
    {
        const auto& rawVersionValue = input.at("scenarioVersion");
        std::uint64_t rawVersion = 0;
        if (rawVersionValue.is_number_unsigned())
            rawVersion = rawVersionValue.get<std::uint64_t>();
        else
        {
            const auto signedVersion = rawVersionValue.get<std::int64_t>();
            if (signedVersion <= 0)
                return fail(error, path + ".scenarioVersion", "Frame scenario version is out of range");
            rawVersion = static_cast<std::uint64_t>(signedVersion);
        }
        if (rawVersion == 0
            || rawVersion > std::numeric_limits<std::uint32_t>::max())
            return fail(error, path + ".scenarioVersion", "Frame scenario version is out of range");
        scenarioVersion = static_cast<std::uint32_t>(rawVersion);
    }

    VariableStore arguments;
    VariableStore locals;

    if (!decodeVariables(input.at("arguments"), arguments, path + ".arguments", error)
        || !decodeVariables(input.at("locals"), locals, path + ".locals", error))
        return false;

    ScriptFrame frame(
        input.at("scenarioId").get<std::string>(),
        input.at("fragmentId").get<std::string>(),
        input.at("returnPointId").get<std::string>(),
        std::move(arguments),
        std::move(locals),
        scenarioVersion);

    if (!frame.isValid())
        return fail(error, path, "Frame scenarioId and fragmentId must not be empty");

    output = std::move(frame);
    return true;
}

bool encodeWaitState(const ScenarioWaitState& waitState, Json& output)
{
    if (std::holds_alternative<NoScenarioWait>(waitState))
    {
        output = {{"kind", "none"}};
        return true;
    }

    if (const auto* choice = std::get_if<PlayerChoiceWait>(&waitState))
    {
        if (choice->choiceSetId.empty() || choice->resumePointId.empty())
            return false;
        output = {
            {"kind", "player_choice"},
            {"choiceSetId", choice->choiceSetId},
            {"resumePointId", choice->resumePointId}
        };
        return true;
    }

    if (const auto* dialogue = std::get_if<ContinueWait>(&waitState))
    {
        if (dialogue->lines.empty()
            || dialogue->currentLineIndex >= dialogue->lines.size()
            || dialogue->resumePointId.empty())
            return false;

        Json lines = Json::array();
        for (const auto& line : dialogue->lines)
        {
            if (line.text.empty()
                || (line.kind != ScenarioTextKind::Narration
                    && line.kind != ScenarioTextKind::Dialogue)
                || (line.kind == ScenarioTextKind::Narration && !line.speaker.empty())
                || (line.kind == ScenarioTextKind::Dialogue && line.speaker.empty()))
                return false;
            lines.push_back({
                {"kind", line.kind == ScenarioTextKind::Narration ? "narration" : "dialogue"},
                {"speaker", line.speaker},
                {"text", line.text}
            });
        }
        output = {
            {"kind", "text_sequence"},
            {"lines", std::move(lines)},
            {"currentLineIndex", dialogue->currentLineIndex},
            {"resumePointId", dialogue->resumePointId}
        };
        return true;
    }

    if (const auto* time = std::get_if<GameTimeWait>(&waitState))
    {
        if (time->targetGameMinute < 0 || time->resumePointId.empty())
            return false;
        output = {
            {"kind", "game_time"},
            {"targetGameMinute", time->targetGameMinute},
            {"resumePointId", time->resumePointId}
        };
        return true;
    }

    const auto& event = std::get<EventWait>(waitState);
    if (event.eventId.empty() || event.resumePointId.empty())
        return false;
    output = {
        {"kind", "event"},
        {"eventId", event.eventId},
        {"resumePointId", event.resumePointId}
    };
    return true;
}

bool decodeWaitState(
    const Json& input,
    ScenarioWaitState& output,
    const std::string& path,
    SaveError& error)
{
    if (!input.is_object()
        || !input.contains("kind") || !input.at("kind").is_string())
        return fail(error, path, "Invalid scenario wait state");

    const auto kind = input.at("kind").get<std::string>();
    if (kind == "none")
    {
        output = NoScenarioWait{};
        return true;
    }

    if (kind == "player_choice")
    {
        if (!input.contains("choiceSetId") || !input.at("choiceSetId").is_string()
            || !input.contains("resumePointId") || !input.at("resumePointId").is_string())
            return fail(error, path, "Invalid player-choice wait state");

        PlayerChoiceWait wait{
            input.at("choiceSetId").get<std::string>(),
            input.at("resumePointId").get<std::string>()
        };
        if (wait.choiceSetId.empty() || wait.resumePointId.empty())
            return fail(error, path, "Player-choice wait identifiers must not be empty");
        output = std::move(wait);
        return true;
    }

    if (kind == "continue")
    {
        if (!input.contains("text") || !input.at("text").is_string()
            || !input.contains("resumePointId") || !input.at("resumePointId").is_string())
            return fail(error, path, "Invalid legacy dialogue wait state");
        ContinueWait wait{
            input.at("text").get<std::string>(),
            input.at("resumePointId").get<std::string>()
        };
        if (wait.currentLine() == nullptr || wait.resumePointId.empty())
            return fail(error, path, "Legacy dialogue wait values must not be empty");
        output = std::move(wait);
        return true;
    }

    if (kind == "text_sequence")
    {
        if (!input.contains("lines") || !input.at("lines").is_array()
            || input.at("lines").empty()
            || !input.contains("currentLineIndex")
            || !(input.at("currentLineIndex").is_number_integer()
                 || input.at("currentLineIndex").is_number_unsigned())
            || !input.contains("resumePointId")
            || !input.at("resumePointId").is_string())
            return fail(error, path, "Invalid text-sequence wait state");

        std::vector<ScenarioTextLine> lines;
        for (std::size_t i = 0; i < input.at("lines").size(); ++i)
        {
            const auto& item = input.at("lines").at(i);
            if (!item.is_object()
                || !item.contains("kind") || !item.at("kind").is_string()
                || !item.contains("speaker") || !item.at("speaker").is_string()
                || !item.contains("text") || !item.at("text").is_string())
                return fail(error, path, "Invalid text-sequence line");

            const auto kindText = item.at("kind").get<std::string>();
            ScenarioTextKind lineKind;
            if (kindText == "narration")
                lineKind = ScenarioTextKind::Narration;
            else if (kindText == "dialogue")
                lineKind = ScenarioTextKind::Dialogue;
            else
                return fail(error, path, "Unknown text-sequence line kind");

            ScenarioTextLine line{
                lineKind,
                item.at("speaker").get<std::string>(),
                item.at("text").get<std::string>()
            };
            if (line.text.empty()
                || (line.kind != ScenarioTextKind::Narration
                    && line.kind != ScenarioTextKind::Dialogue)
                || (line.kind == ScenarioTextKind::Narration && !line.speaker.empty())
                || (line.kind == ScenarioTextKind::Dialogue && line.speaker.empty()))
                return fail(error, path, "Invalid text-sequence line values");
            lines.push_back(std::move(line));
        }

        std::uint64_t rawIndex = 0;
        const auto& rawIndexValue = input.at("currentLineIndex");
        if (rawIndexValue.is_number_unsigned())
            rawIndex = rawIndexValue.get<std::uint64_t>();
        else
        {
            const auto signedIndex = rawIndexValue.get<std::int64_t>();
            if (signedIndex < 0)
                return fail(error, path, "Text-sequence position is out of range");
            rawIndex = static_cast<std::uint64_t>(signedIndex);
        }
        const auto resumePoint = input.at("resumePointId").get<std::string>();
        if (rawIndex >= lines.size() || resumePoint.empty())
            return fail(error, path, "Text-sequence position is out of range");

        ContinueWait wait{std::move(lines), resumePoint};
        wait.currentLineIndex = static_cast<std::size_t>(rawIndex);
        output = std::move(wait);
        return true;
    }

    if (kind == "game_time")
    {
        if (!input.contains("targetGameMinute")
            || !(input.at("targetGameMinute").is_number_integer()
                 || input.at("targetGameMinute").is_number_unsigned())
            || !input.contains("resumePointId")
            || !input.at("resumePointId").is_string())
            return fail(error, path, "Invalid game-time wait state");

        const auto& rawTarget = input.at("targetGameMinute");
        std::int64_t target = 0;
        if (rawTarget.is_number_unsigned())
        {
            const auto unsignedTarget = rawTarget.get<std::uint64_t>();
            if (unsignedTarget > static_cast<std::uint64_t>(
                    std::numeric_limits<std::int64_t>::max()))
                return fail(error, path, "Game-time target is out of range");
            target = static_cast<std::int64_t>(unsignedTarget);
        }
        else
        {
            target = rawTarget.get<std::int64_t>();
        }

        const auto resume = input.at("resumePointId").get<std::string>();
        if (target < 0 || resume.empty())
            return fail(error, path, "Game-time wait values are invalid");
        output = GameTimeWait{target, resume};
        return true;
    }

    if (kind == "event")
    {
        if (!input.contains("eventId") || !input.at("eventId").is_string()
            || !input.contains("resumePointId") || !input.at("resumePointId").is_string())
            return fail(error, path, "Invalid event wait state");

        EventWait wait{
            input.at("eventId").get<std::string>(),
            input.at("resumePointId").get<std::string>()
        };
        if (wait.eventId.empty() || wait.resumePointId.empty())
            return fail(error, path, "Event wait identifiers must not be empty");
        output = std::move(wait);
        return true;
    }

    return fail(error, path, "Unknown scenario wait kind");
}

bool encodeResumeInput(const std::optional<ScenarioResumeInput>& input, Json& output)
{
    if (!input)
    {
        output = nullptr;
        return true;
    }

    const char* reason = nullptr;
    switch (input->reason)
    {
    case ScenarioResumeReason::PlayerChoice: reason = "player_choice"; break;
    case ScenarioResumeReason::PlayerContinue: reason = "player_continue"; break;
    case ScenarioResumeReason::GameTime: reason = "game_time"; break;
    case ScenarioResumeReason::Event: reason = "event"; break;
    }
    if (!reason)
        return false;

    if ((input->reason == ScenarioResumeReason::GameTime
            || input->reason == ScenarioResumeReason::PlayerContinue)
            ? !input->payload.empty()
            : input->payload.empty())
        return false;

    output = {{"reason", reason}, {"payload", input->payload}};
    return true;
}

bool decodeResumeInput(
    const Json& input,
    std::optional<ScenarioResumeInput>& output,
    const std::string& path,
    SaveError& error)
{
    if (input.is_null())
    {
        output.reset();
        return true;
    }
    if (!input.is_object() || !input.contains("reason")
        || !input.at("reason").is_string() || !input.contains("payload")
        || !input.at("payload").is_string())
        return fail(error, path, "Invalid pending scenario resume input");

    const auto reasonText = input.at("reason").get<std::string>();
    ScenarioResumeReason reason;
    if (reasonText == "player_choice") reason = ScenarioResumeReason::PlayerChoice;
    else if (reasonText == "player_continue") reason = ScenarioResumeReason::PlayerContinue;
    else if (reasonText == "game_time") reason = ScenarioResumeReason::GameTime;
    else if (reasonText == "event") reason = ScenarioResumeReason::Event;
    else return fail(error, path + ".reason", "Unknown scenario resume reason");

    auto payload = input.at("payload").get<std::string>();
    if ((reason == ScenarioResumeReason::GameTime
            || reason == ScenarioResumeReason::PlayerContinue)
            ? !payload.empty()
            : payload.empty())
        return fail(error, path, "Scenario resume payload is inconsistent with its reason");

    output = ScenarioResumeInput{reason, std::move(payload)};
    return true;
}

bool encodeInstance(const ScenarioInstanceState& instance, Json& output)
{
    Json variables;
    Json waitState;
    Json resumeInput;
    if ((instance.pendingResumeInput
            && !std::holds_alternative<NoScenarioWait>(instance.waitState))
        || !encodeVariables(instance.variables, variables)
        || !encodeWaitState(instance.waitState, waitState)
        || !encodeResumeInput(instance.pendingResumeInput, resumeInput))
        return false;

    Json frames = Json::array();
    for (const auto& frame : instance.execution.frames())
    {
        Json encoded;
        if (!encodeFrame(frame, encoded))
            return false;
        frames.push_back(std::move(encoded));
    }

    output = {
        {"instanceId", instance.instanceId},
        {"scenarioId", instance.scenarioId},
        {"scenarioVersion", instance.scenarioVersion},
        {"variables", std::move(variables)},
        {"frames", std::move(frames)},
        {"waitState", std::move(waitState)},
        {"pendingResumeInput", std::move(resumeInput)}
    };
    return true;
}

bool decodeInstance(
    const Json& input,
    ScenarioInstanceState& output,
    const std::string& path,
    SaveError& error)
{
    if (!input.is_object()
        || !input.contains("instanceId") || !input.at("instanceId").is_string()
        || !input.contains("scenarioId") || !input.at("scenarioId").is_string()
        || !input.contains("scenarioVersion")
        || !(input.at("scenarioVersion").is_number_integer()
             || input.at("scenarioVersion").is_number_unsigned())
        || !input.contains("variables") || !input.contains("frames")
        || !input.at("frames").is_array())
        return fail(error, path, "Invalid scenario instance");

    ScenarioInstanceState instance;
    const auto& rawVersionValue = input.at("scenarioVersion");
    std::uint64_t rawVersion = 0;
    if (rawVersionValue.is_number_unsigned())
        rawVersion = rawVersionValue.get<std::uint64_t>();
    else
    {
        const auto signedVersion = rawVersionValue.get<std::int64_t>();
        if (signedVersion <= 0)
            return fail(error, path + ".scenarioVersion", "Scenario version is out of range");
        rawVersion = static_cast<std::uint64_t>(signedVersion);
    }
    if (rawVersion == 0
        || rawVersion > std::numeric_limits<std::uint32_t>::max())
        return fail(error, path + ".scenarioVersion", "Scenario version is out of range");

    instance.instanceId = input.at("instanceId").get<std::string>();
    instance.scenarioId = input.at("scenarioId").get<std::string>();
    instance.scenarioVersion = static_cast<std::uint32_t>(rawVersion);

    if (instance.instanceId.empty() || instance.scenarioId.empty()
        || instance.scenarioVersion == 0)
        return fail(error, path, "Scenario instance identifiers and version must be valid");

    if (!decodeVariables(input.at("variables"), instance.variables,
                         path + ".variables", error))
        return false;

    std::vector<ScriptFrame> frames;
    frames.reserve(input.at("frames").size());

    std::size_t index = 0;
    for (const auto& rawFrame : input.at("frames"))
    {
        ScriptFrame frame;
        if (!decodeFrame(rawFrame, frame,
                         path + ".frames[" + std::to_string(index) + "]", error))
            return false;
        frames.push_back(std::move(frame));
        ++index;
    }

    if (frames.empty())
        return fail(error, path + ".frames", "Active scenario must have an execution frame");

    if (!instance.execution.restore(std::move(frames)))
        return fail(error, path + ".frames", "Invalid execution stack");

    // Saves written before wait-state support omit this field and resume
    // with no pending wait.
    if (input.contains("waitState")
        && !decodeWaitState(input.at("waitState"), instance.waitState,
                            path + ".waitState", error))
        return false;

    if (input.contains("pendingResumeInput")
        && !decodeResumeInput(input.at("pendingResumeInput"),
                              instance.pendingResumeInput,
                              path + ".pendingResumeInput", error))
        return false;

    if (instance.pendingResumeInput
        && !std::holds_alternative<NoScenarioWait>(instance.waitState))
        return fail(error, path + ".pendingResumeInput",
                    "A resumed scenario cannot also be waiting");

    output = std::move(instance);
    return true;
}
}

std::string_view ScenarioSaveSerializer::sectionId() const noexcept
{
    return "scenarios";
}

std::uint32_t ScenarioSaveSerializer::schemaVersion() const noexcept
{
    return 2;
}

bool ScenarioSaveSerializer::supportsSchemaVersion(std::uint32_t version) const noexcept
{
    return version == 1 || version == 2;
}

bool ScenarioSaveSerializer::required() const noexcept
{
    return false;
}

bool ScenarioSaveSerializer::serialize(
    const GameState& state,
    SaveValue& value,
    SaveError& error) const
{
    Json encoded;
    Json globals;

    if (!encodeVariables(state.scenarios.globalVariables, globals))
    {
        error = {SaveErrorCode::SectionSerializationFailed, "scenarios",
                 "scenarios.globalVariables", "Could not encode script variables"};
        return false;
    }

    encoded["globalVariables"] = std::move(globals);
    encoded["instances"] = Json::array();

    std::unordered_set<std::string> ids;
    for (const auto& instance : state.scenarios.instances)
    {
        if (instance.instanceId.empty() || instance.scenarioId.empty()
            || instance.scenarioVersion == 0 || instance.execution.empty()
            || !ids.insert(instance.instanceId).second)
        {
            error = {SaveErrorCode::SectionSerializationFailed, "scenarios",
                     "scenarios.instances", "Invalid or duplicate active scenario instance"};
            return false;
        }

        Json encodedInstance;
        if (!encodeInstance(instance, encodedInstance))
        {
            error = {SaveErrorCode::SectionSerializationFailed, "scenarios",
                     "scenarios.instances", "Could not encode scenario instance"};
            return false;
        }
        encoded["instances"].push_back(std::move(encodedInstance));
    }

    value = std::move(encoded);
    error = {};
    return true;
}

bool ScenarioSaveSerializer::deserialize(
    const SaveValue& value,
    GameState& state,
    SaveError& error) const
{
    return deserializeVersioned(value, schemaVersion(), state, error);
}

bool ScenarioSaveSerializer::deserializeVersioned(
    const SaveValue& value,
    std::uint32_t version,
    GameState& state,
    SaveError& error) const
{
    if (!supportsSchemaVersion(version))
        return fail(error, "schemaVersion", "Unsupported scenario section schema version");
    if (!value.is_object()
        || !value.contains("globalVariables")
        || !value.contains("instances")
        || !value.at("instances").is_array())
        return fail(error, "scenarios", "Invalid scenarios section");

    ScenarioRuntimeState decoded;
    if (!decodeVariables(value.at("globalVariables"), decoded.globalVariables,
                         "scenarios.globalVariables", error))
        return false;

    std::unordered_set<std::string> ids;
    decoded.instances.reserve(value.at("instances").size());

    std::size_t index = 0;
    for (const auto& rawInstance : value.at("instances"))
    {
        ScenarioInstanceState instance;
        const std::string path = "scenarios.instances[" + std::to_string(index) + "]";
        if (!decodeInstance(rawInstance, instance, path, error))
            return false;

        if (!ids.insert(instance.instanceId).second)
            return fail(error, path + ".instanceId", "Duplicate scenario instance ID");

        decoded.instances.push_back(std::move(instance));
        ++index;
    }

    state.scenarios = std::move(decoded);
    error = {};
    return true;
}
