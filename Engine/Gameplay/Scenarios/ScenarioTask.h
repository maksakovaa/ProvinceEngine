#pragma once

#include "ScenarioInstruction.h"

#include <coroutine>
#include <exception>
#include <optional>
#include <utility>

enum class ScenarioTaskResumeStatus
{
    InvalidTask,
    Suspended,
    Completed,
    Failed
};

// Owns one coroutine frame. The current instruction is valid until the next
// resume or task destruction. The task itself is transient and never saved.
class ScenarioTask final
{
public:
    struct promise_type
    {
        std::optional<ScenarioInstruction> instruction;
        std::exception_ptr exception;

        ScenarioTask get_return_object() noexcept
        {
            return ScenarioTask{
                std::coroutine_handle<promise_type>::from_promise(*this)};
        }

        std::suspend_always initial_suspend() const noexcept { return {}; }
        std::suspend_always final_suspend() const noexcept { return {}; }

        std::suspend_always yield_value(ScenarioInstruction value)
        {
            instruction.emplace(std::move(value));
            return {};
        }

        void return_void() const noexcept {}

        void unhandled_exception() noexcept
        {
            exception = std::current_exception();
        }
    };

    using Handle = std::coroutine_handle<promise_type>;

    ScenarioTask() noexcept = default;
    explicit ScenarioTask(Handle handle) noexcept : m_handle(handle) {}

    ~ScenarioTask()
    {
        reset();
    }

    ScenarioTask(const ScenarioTask&) = delete;
    ScenarioTask& operator=(const ScenarioTask&) = delete;

    ScenarioTask(ScenarioTask&& other) noexcept
        : m_handle(std::exchange(other.m_handle, {}))
    {
    }

    ScenarioTask& operator=(ScenarioTask&& other) noexcept
    {
        if (this != &other)
        {
            reset();
            m_handle = std::exchange(other.m_handle, {});
        }
        return *this;
    }

    bool valid() const noexcept { return static_cast<bool>(m_handle); }

    bool done() const noexcept
    {
        return m_handle && m_handle.done();
    }

    ScenarioTaskResumeStatus resume() noexcept
    {
        if (!m_handle)
            return ScenarioTaskResumeStatus::InvalidTask;

        if (m_handle.done())
            return m_handle.promise().exception
                ? ScenarioTaskResumeStatus::Failed
                : ScenarioTaskResumeStatus::Completed;

        m_handle.promise().instruction.reset();
        m_handle.resume();

        if (m_handle.promise().exception)
            return ScenarioTaskResumeStatus::Failed;

        return m_handle.done()
            ? ScenarioTaskResumeStatus::Completed
            : ScenarioTaskResumeStatus::Suspended;
    }

    const ScenarioInstruction* currentInstruction() const noexcept
    {
        if (!m_handle || !m_handle.promise().instruction)
            return nullptr;

        return &*m_handle.promise().instruction;
    }

    std::exception_ptr exception() const noexcept
    {
        return m_handle ? m_handle.promise().exception : std::exception_ptr{};
    }

    void reset() noexcept
    {
        if (m_handle)
        {
            m_handle.destroy();
            m_handle = {};
        }
    }

private:
    Handle m_handle{};
};
