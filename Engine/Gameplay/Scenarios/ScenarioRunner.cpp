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


}

ScenarioRunResult ScenarioRunner::run(
    GameState& state,
    std::string_view instanceId,
    std::size_t instructionBudget) const
{
    const std::string id(instanceId);
    ScenarioRuntime runtime;
    std::size_t processed = 0;
    ScenarioExecutionTrace trace;
    const auto finish = [&](ScenarioRunStatus status,
                            std::exception_ptr exception = {})
    {
        ScenarioRunResult output{status, id, processed, std::move(exception)};
        output.trace = std::move(trace);
        return output;
    };

    if (id.empty())
        return finish(ScenarioRunStatus::InvalidInstance);

    if (instructionBudget == 0)
        return finish(ScenarioRunStatus::InstructionBudgetExhausted);

    while (processed < instructionBudget)
    {
        std::size_t instanceIndex = 0;
        bool ambiguous = false;
        ScenarioInstanceState* instance =
            findInstance(state, id, instanceIndex, ambiguous);

        if (!instance || ambiguous)
            return finish(ScenarioRunStatus::InvalidInstance);

        if (!std::holds_alternative<NoScenarioWait>(instance->waitState))
            return finish(ScenarioRunStatus::Waiting);

        ScriptFrame* frame = instance->execution.current();
        if (!frame || !frame->isValid())
            return finish(ScenarioRunStatus::InvalidExecutionState);

        const std::string sourceScenarioId = frame->scenarioId();
        const std::uint32_t sourceVersion = frame->scenarioVersion();
        const std::string sourceFragmentId = frame->fragmentId();

        if (!m_registry.find(frame->scenarioId(), frame->scenarioVersion()))
            return finish(ScenarioRunStatus::MissingScenario);

        if (!m_registry.hasFactory(
                frame->scenarioId(), frame->scenarioVersion(), frame->fragmentId()))
            return finish(ScenarioRunStatus::MissingFragmentFactory);

        std::optional<ScenarioInstruction> instruction;
        ScenarioTaskResumeStatus taskStatus = ScenarioTaskResumeStatus::InvalidTask;
        std::exception_ptr exception;

        // The task and its reference-based context are destroyed before any
        // operation that can reallocate instances or execution frames.
        {
            auto context = runtime.executionContext(state, id);
            if (!context)
                return finish(ScenarioRunStatus::InvalidExecutionState);

            auto task = m_registry.createTask(
                frame->scenarioId(),
                frame->scenarioVersion(),
                frame->fragmentId(),
                *context);

            if (!task.valid())
                return finish(ScenarioRunStatus::MissingFragmentFactory);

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
            return finish(ScenarioRunStatus::Failed, exception);

        if (taskStatus == ScenarioTaskResumeStatus::InvalidTask)
            return finish(ScenarioRunStatus::MissingFragmentFactory);

        if (taskStatus == ScenarioTaskResumeStatus::Completed)
        {
            trace.push_back({ScenarioTraceEventKind::CoroutineCompleted, id,
                sourceScenarioId, sourceVersion, sourceFragmentId});
            state.scenarios.instances.erase(
                state.scenarios.instances.begin()
                + static_cast<std::ptrdiff_t>(instanceIndex));
            return finish(ScenarioRunStatus::Completed);
        }

        if (!instruction || !isValidScenarioInstruction(*instruction))
            return finish(ScenarioRunStatus::InvalidInstruction);

        const auto hasContinuation = [this](
            std::string_view scenarioId,
            std::uint32_t version,
            std::string_view fragmentId)
        {
            return m_registry.containsFragment(scenarioId, version, fragmentId)
                && m_registry.hasFactory(scenarioId, version, fragmentId);
        };
        bool referencesValid = true;
        if (const auto* next = std::get_if<ContinueInstruction>(&*instruction))
            referencesValid = hasContinuation(
                frame->scenarioId(), frame->scenarioVersion(), next->nextPointId);
        else if (const auto* wait = std::get_if<WaitForChoiceInstruction>(&*instruction))
            referencesValid = hasContinuation(
                frame->scenarioId(), frame->scenarioVersion(), wait->resumePointId);
        else if (const auto* wait = std::get_if<WaitForContinueInstruction>(&*instruction))
            referencesValid = hasContinuation(
                frame->scenarioId(), frame->scenarioVersion(), wait->resumePointId);
        else if (const auto* sequence = std::get_if<ShowTextSequenceInstruction>(&*instruction))
            referencesValid = hasContinuation(
                frame->scenarioId(), frame->scenarioVersion(), sequence->resumePointId);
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
            return finish(ScenarioRunStatus::InvalidInstructionReference);

        // Reacquire the instance and frame after destroying the coroutine.
        instance = findInstance(state, id, instanceIndex, ambiguous);
        if (!instance || ambiguous || !instance->execution.current())
            return finish(ScenarioRunStatus::InvalidExecutionState);
        frame = instance->execution.current();

        if (const auto* next = std::get_if<ContinueInstruction>(&*instruction))
        {
            trace.push_back({ScenarioTraceEventKind::Continue, id,
                sourceScenarioId, sourceVersion, sourceFragmentId,
                sourceScenarioId, sourceVersion, next->nextPointId});
            std::string nextPoint = next->nextPointId;
            frame->m_fragmentId.swap(nextPoint);
            continue;
        }

        if (const auto* wait = std::get_if<WaitForChoiceInstruction>(&*instruction))
        {
            trace.push_back({ScenarioTraceEventKind::WaitForChoice, id,
                sourceScenarioId, sourceVersion, sourceFragmentId,
                sourceScenarioId, sourceVersion, wait->resumePointId,
                wait->choiceSetId});
            std::string resumePoint = wait->resumePointId;
            PlayerChoiceWait waitState{wait->choiceSetId, wait->resumePointId};
            frame->m_fragmentId.swap(resumePoint);
            instance->waitState = std::move(waitState);
            return finish(ScenarioRunStatus::Waiting);
        }

        if (const auto* wait = std::get_if<WaitForContinueInstruction>(&*instruction))
        {
            trace.push_back({ScenarioTraceEventKind::WaitForContinue, id,
                sourceScenarioId, sourceVersion, sourceFragmentId,
                sourceScenarioId, sourceVersion, wait->resumePointId, wait->text});
            std::string resumePoint = wait->resumePointId;
            ContinueWait waitState{wait->text, wait->resumePointId};
            frame->m_fragmentId.swap(resumePoint);
            instance->waitState = std::move(waitState);
            return finish(ScenarioRunStatus::Waiting);
        }

        if (const auto* sequence = std::get_if<ShowTextSequenceInstruction>(&*instruction))
        {
            trace.push_back({ScenarioTraceEventKind::WaitForContinue, id,
                sourceScenarioId, sourceVersion, sourceFragmentId,
                sourceScenarioId, sourceVersion, sequence->resumePointId,
                std::to_string(sequence->lines.size()) + " text lines"});
            std::string resumePoint = sequence->resumePointId;
            ContinueWait waitState{sequence->lines, sequence->resumePointId};
            frame->m_fragmentId.swap(resumePoint);
            instance->waitState = std::move(waitState);
            return finish(ScenarioRunStatus::Waiting);
        }

        if (const auto* wait = std::get_if<WaitForGameTimeInstruction>(&*instruction))
        {
            trace.push_back({ScenarioTraceEventKind::WaitForGameTime, id,
                sourceScenarioId, sourceVersion, sourceFragmentId,
                sourceScenarioId, sourceVersion, wait->resumePointId,
                std::to_string(wait->targetGameMinute)});
            std::string resumePoint = wait->resumePointId;
            GameTimeWait waitState{wait->targetGameMinute, wait->resumePointId};
            frame->m_fragmentId.swap(resumePoint);
            instance->waitState = std::move(waitState);
            return finish(ScenarioRunStatus::Waiting);
        }

        if (const auto* wait = std::get_if<WaitForEventInstruction>(&*instruction))
        {
            trace.push_back({ScenarioTraceEventKind::WaitForEvent, id,
                sourceScenarioId, sourceVersion, sourceFragmentId,
                sourceScenarioId, sourceVersion, wait->resumePointId,
                wait->eventId});
            std::string resumePoint = wait->resumePointId;
            EventWait waitState{wait->eventId, wait->resumePointId};
            frame->m_fragmentId.swap(resumePoint);
            instance->waitState = std::move(waitState);
            return finish(ScenarioRunStatus::Waiting);
        }

        if (const auto* call = std::get_if<CallInstruction>(&*instruction))
        {
            if (!m_registry.find(call->scenarioId, call->scenarioVersion)
                || !m_registry.hasFactory(
                    call->scenarioId, call->scenarioVersion, call->fragmentId))
                return finish(ScenarioRunStatus::MissingFragmentFactory);

            trace.push_back({ScenarioTraceEventKind::Call, id,
                sourceScenarioId, sourceVersion, sourceFragmentId,
                call->scenarioId, call->scenarioVersion, call->fragmentId,
                call->returnPointId});
            ScriptFrame callee{
                call->scenarioId,
                call->fragmentId,
                call->returnPointId,
                call->arguments,
                {},
                call->scenarioVersion
            };
            if (!instance->execution.push(std::move(callee)))
                return finish(ScenarioRunStatus::InvalidExecutionState);
            continue;
        }

        if (std::holds_alternative<ReturnInstruction>(*instruction))
        {
            if (instance->execution.depth() < 2)
            {
                trace.push_back({ScenarioTraceEventKind::Return, id,
                    frame->scenarioId(), frame->scenarioVersion(), frame->fragmentId()});
                state.scenarios.instances.erase(
                    state.scenarios.instances.begin()
                    + static_cast<std::ptrdiff_t>(instanceIndex));
                return finish(ScenarioRunStatus::Completed);
            }

            const std::string calleeScenarioId = frame->scenarioId();
            const std::uint32_t calleeVersion = frame->scenarioVersion();
            const std::string calleeFragmentId = frame->fragmentId();
            auto returned = instance->execution.pop();
            if (!returned || returned->returnPointId().empty())
                return finish(ScenarioRunStatus::InvalidExecutionState);

            frame = instance->execution.current();
            if (!frame)
                return finish(ScenarioRunStatus::InvalidExecutionState);

            std::string returnPoint = returned->returnPointId();
            trace.push_back({ScenarioTraceEventKind::Return, id,
                calleeScenarioId, calleeVersion, calleeFragmentId,
                frame->scenarioId(), frame->scenarioVersion(), returnPoint});
            frame->m_fragmentId.swap(returnPoint);
            continue;
        }

        if (std::holds_alternative<CompleteInstruction>(*instruction))
        {
            trace.push_back({ScenarioTraceEventKind::Complete, id,
                sourceScenarioId, sourceVersion, sourceFragmentId});
            state.scenarios.instances.erase(
                state.scenarios.instances.begin()
                + static_cast<std::ptrdiff_t>(instanceIndex));
            return finish(ScenarioRunStatus::Completed);
        }
    }

    return finish(ScenarioRunStatus::InstructionBudgetExhausted);
}
