#include "ScenarioRuntime.h"

#include <utility>

ScenarioResumeResult ScenarioRuntime::resume(
    GameState& state,
    const ScenarioResumeRequest& request) const
{
    if (request.instanceId.empty() || request.resumePointId.empty())
        return {ScenarioResumeStatus::InvalidRequest};

    ScenarioInstanceState* target = nullptr;
    for (auto& instance : state.scenarios.instances)
    {
        if (instance.instanceId != request.instanceId)
            continue;

        if (target)
            return {ScenarioResumeStatus::AmbiguousInstance};

        target = &instance;
    }

    if (!target)
        return {ScenarioResumeStatus::InstanceNotFound};

    std::string payload;
    const auto& wait = target->waitState;

    if (request.reason == ScenarioResumeReason::PlayerChoice)
    {
        const auto* choice = std::get_if<PlayerChoiceWait>(&wait);
        if (!choice || choice->resumePointId != request.resumePointId
            || request.payload.empty())
            return {ScenarioResumeStatus::StaleRequest};
        payload = request.payload;
    }
    else if (request.reason == ScenarioResumeReason::GameTime)
    {
        const auto* time = std::get_if<GameTimeWait>(&wait);
        if (!time || time->resumePointId != request.resumePointId
            || !request.payload.empty())
            return {ScenarioResumeStatus::StaleRequest};
    }
    else if (request.reason == ScenarioResumeReason::Event)
    {
        const auto* event = std::get_if<EventWait>(&wait);
        if (!event || event->resumePointId != request.resumePointId
            || event->eventId != request.payload)
            return {ScenarioResumeStatus::StaleRequest};
        payload = request.payload;
    }
    else
    {
        return {ScenarioResumeStatus::InvalidRequest};
    }

    ScriptFrame* frame = target->execution.current();
    if (!frame || !frame->isValid())
        return {ScenarioResumeStatus::InvalidExecutionState};

    // Prepare all potentially allocating result data before mutating state.
    ScenarioResumeResult result{
        ScenarioResumeStatus::Resumed,
        target->instanceId,
        request.resumePointId,
        request.reason,
        std::move(payload)
    };

    std::string nextFragmentId = request.resumePointId;
    frame->m_fragmentId.swap(nextFragmentId);
    target->waitState.emplace<NoScenarioWait>();
    return result;
}

std::optional<ScriptExecutionContext> ScenarioRuntime::executionContext(
    GameState& state,
    std::string_view instanceId) const
{
    if (instanceId.empty())
        return std::nullopt;

    ScenarioInstanceState* target = nullptr;
    for (auto& instance : state.scenarios.instances)
    {
        if (instance.instanceId != instanceId)
            continue;

        if (target)
            return std::nullopt;

        target = &instance;
    }

    if (!target)
        return std::nullopt;

    ScriptFrame* frame = target->execution.current();
    if (!frame || !frame->isValid())
        return std::nullopt;

    return ScriptExecutionContext(
        state.scenarios.globalVariables,
        target->variables,
        *frame);
}
