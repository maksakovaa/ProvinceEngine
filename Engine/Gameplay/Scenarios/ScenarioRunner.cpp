#include "ScenarioRunner.h"

#include "ScenarioRuntime.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace
{
ScenarioInstanceState* findInstance(
    GameState& state,
    std::string_view instanceId,
    std::size_t& index,
    bool& ambiguous)
{
    ScenarioInstanceState* found = nullptr;
    ambiguous = false;

    for (std::size_t i = 0; i < state.scenarios.instances.size(); ++i)
    {
        auto& instance = state.scenarios.instances[i];
        if (instance.instanceId != instanceId)
            continue;

        if (found)
        {
            ambiguous = true;
            return nullptr;
        }

        found = &instance;
        index = i;
    }

    return found;
}

ScenarioRunResult result(
    ScenarioRunStatus status,
    const std::string& id,
    std::size_t processed,
    std::exception_ptr exception = {})
{
    return {status, id, processed, std::move(exception)};
}
}

ScenarioRunResult ScenarioRunner::run(
    GameState& state,
    std::string_view instanceId,
    std::size_t instructionBudget) const
{
    const std::string id(instanceId);
    if (id.empty())
        return result(ScenarioRunStatus::InvalidInstance, id, 0);

    if (instructionBudget == 0)
        return result(ScenarioRunStatus::InstructionBudgetExhausted, id, 0);

    ScenarioRuntime runtime;
    std::size_t processed = 0;

    while (processed < instructionBudget)
    {
        std::size_t instanceIndex = 0;
        bool ambiguous = false;
        ScenarioInstanceState* instance =
            findInstance(state, id, instanceIndex, ambiguous);

        if (!instance || ambiguous)
            return result(ScenarioRunStatus::InvalidInstance, id, processed);

        if (!std::holds_alternative<NoScenarioWait>(instance->waitState))
            return result(ScenarioRunStatus::Waiting, id, processed);

        ScriptFrame* frame = instance->execution.current();
        if (!frame || !frame->isValid())
            return result(ScenarioRunStatus::InvalidExecutionState, id, processed);

        if (!m_registry.find(frame->scenarioId(), frame->scenarioVersion()))
            return result(ScenarioRunStatus::MissingScenario, id, processed);

        if (!m_registry.hasFactory(
                frame->scenarioId(), frame->scenarioVersion(), frame->fragmentId()))
            return result(ScenarioRunStatus::MissingFragmentFactory, id, processed);

        std::optional<ScenarioInstruction> instruction;
        ScenarioTaskResumeStatus taskStatus = ScenarioTaskResumeStatus::InvalidTask;
        std::exception_ptr exception;

        // The task and its reference-based context are destroyed before any
        // operation that can reallocate instances or execution frames.
        {
            auto context = runtime.executionContext(state, id);
            if (!context)
                return result(ScenarioRunStatus::InvalidExecutionState, id, processed);

            auto task = m_registry.createTask(
                frame->scenarioId(),
                frame->scenarioVersion(),
                frame->fragmentId(),
                *context);

            if (!task.valid())
                return result(ScenarioRunStatus::MissingFragmentFactory, id, processed);

            taskStatus = task.resume();
            if (taskStatus == ScenarioTaskResumeStatus::Failed)
                exception = task.exception();
            else if (taskStatus == ScenarioTaskResumeStatus::Suspended)
            {
                if (const auto* yielded = task.currentInstruction())
                    instruction = *yielded;
            }
        }

        ++processed;

        if (taskStatus == ScenarioTaskResumeStatus::Failed)
            return result(ScenarioRunStatus::Failed, id, processed, exception);

        if (taskStatus == ScenarioTaskResumeStatus::InvalidTask)
            return result(ScenarioRunStatus::MissingFragmentFactory, id, processed);

        if (taskStatus == ScenarioTaskResumeStatus::Completed)
        {
            state.scenarios.instances.erase(
                state.scenarios.instances.begin()
                + static_cast<std::ptrdiff_t>(instanceIndex));
            return result(ScenarioRunStatus::Completed, id, processed);
        }

        if (!instruction || !isValidScenarioInstruction(*instruction))
            return result(ScenarioRunStatus::InvalidInstruction, id, processed);

        const auto hasContinuation = [this](
            std::string_view scenarioId,
            std::uint32_t version,
            std::string_view fragmentId)
        {
            return m_registry.containsFragment(scenarioId, version, fragmentId)
                && m_registry.hasFactory(scenarioId, version, fragmentId);
        };
        const auto* sourceDefinition = m_registry.find(
            frame->scenarioId(), frame->scenarioVersion());
        if (!sourceDefinition)
            return result(ScenarioRunStatus::MissingScenario, id, processed);

        bool referencesValid = true;
        if (const auto* next = std::get_if<ContinueInstruction>(&*instruction))
            referencesValid = hasContinuation(
                frame->scenarioId(), frame->scenarioVersion(), next->nextPointId);
        else if (const auto* wait = std::get_if<WaitForChoiceInstruction>(&*instruction))
            referencesValid = hasContinuation(
                frame->scenarioId(), frame->scenarioVersion(), wait->resumePointId);
        else if (const auto* wait = std::get_if<WaitForGameTimeInstruction>(&*instruction))
            referencesValid = hasContinuation(
                frame->scenarioId(), frame->scenarioVersion(), wait->resumePointId);
        else if (const auto* wait = std::get_if<WaitForEventInstruction>(&*instruction))
            referencesValid = hasContinuation(
                frame->scenarioId(), frame->scenarioVersion(), wait->resumePointId);
        else if (const auto* call = std::get_if<CallInstruction>(&*instruction))
            referencesValid = hasContinuation(
                    frame->scenarioId(), frame->scenarioVersion(), call->returnPointId)
                && hasContinuation(
                    call->scenarioId, call->scenarioVersion, call->fragmentId);

        if (!referencesValid)
            return result(ScenarioRunStatus::InvalidInstructionReference, id, processed);

        // Reacquire the instance and frame after destroying the coroutine.
        instance = findInstance(state, id, instanceIndex, ambiguous);
        if (!instance || ambiguous || !instance->execution.current())
            return result(ScenarioRunStatus::InvalidExecutionState, id, processed);
        frame = instance->execution.current();

        if (const auto* next = std::get_if<ContinueInstruction>(&*instruction))
        {
            std::string nextPoint = next->nextPointId;
            frame->m_fragmentId.swap(nextPoint);
            continue;
        }

        if (const auto* wait = std::get_if<WaitForChoiceInstruction>(&*instruction))
        {
            std::string resumePoint = wait->resumePointId;
            PlayerChoiceWait waitState{wait->choiceSetId, wait->resumePointId};
            frame->m_fragmentId.swap(resumePoint);
            instance->waitState = std::move(waitState);
            return result(ScenarioRunStatus::Waiting, id, processed);
        }

        if (const auto* wait = std::get_if<WaitForGameTimeInstruction>(&*instruction))
        {
            std::string resumePoint = wait->resumePointId;
            GameTimeWait waitState{wait->targetGameMinute, wait->resumePointId};
            frame->m_fragmentId.swap(resumePoint);
            instance->waitState = std::move(waitState);
            return result(ScenarioRunStatus::Waiting, id, processed);
        }

        if (const auto* wait = std::get_if<WaitForEventInstruction>(&*instruction))
        {
            std::string resumePoint = wait->resumePointId;
            EventWait waitState{wait->eventId, wait->resumePointId};
            frame->m_fragmentId.swap(resumePoint);
            instance->waitState = std::move(waitState);
            return result(ScenarioRunStatus::Waiting, id, processed);
        }

        if (const auto* call = std::get_if<CallInstruction>(&*instruction))
        {
            if (!m_registry.find(call->scenarioId, call->scenarioVersion)
                || !m_registry.hasFactory(
                    call->scenarioId, call->scenarioVersion, call->fragmentId))
                return result(ScenarioRunStatus::MissingFragmentFactory, id, processed);

            ScriptFrame callee{
                call->scenarioId,
                call->fragmentId,
                call->returnPointId,
                call->arguments,
                {},
                call->scenarioVersion
            };
            if (!instance->execution.push(std::move(callee)))
                return result(ScenarioRunStatus::InvalidExecutionState, id, processed);
            continue;
        }

        if (std::holds_alternative<ReturnInstruction>(*instruction))
        {
            if (instance->execution.depth() < 2)
            {
                state.scenarios.instances.erase(
                    state.scenarios.instances.begin()
                    + static_cast<std::ptrdiff_t>(instanceIndex));
                return result(ScenarioRunStatus::Completed, id, processed);
            }

            auto returned = instance->execution.pop();
            if (!returned || returned->returnPointId().empty())
                return result(ScenarioRunStatus::InvalidExecutionState, id, processed);

            frame = instance->execution.current();
            if (!frame)
                return result(ScenarioRunStatus::InvalidExecutionState, id, processed);

            std::string returnPoint = returned->returnPointId();
            frame->m_fragmentId.swap(returnPoint);
            continue;
        }

        if (std::holds_alternative<CompleteInstruction>(*instruction))
        {
            state.scenarios.instances.erase(
                state.scenarios.instances.begin()
                + static_cast<std::ptrdiff_t>(instanceIndex));
            return result(ScenarioRunStatus::Completed, id, processed);
        }
    }

    return result(
        ScenarioRunStatus::InstructionBudgetExhausted,
        id,
        processed);
}
