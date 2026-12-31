#pragma once

#include "ScriptFrame.h"
#include "ScenarioWaitState.h"

#include <optional>
#include <utility>

#include <string_view>

enum class VariableScope
{
    Global,
    Instance,
    Local
};

// Resolves reads using QSP-like shadowing order:
// local -> arguments -> scenario instance -> global.
// Writes always name their destination scope explicitly.
class ScriptExecutionContext final
{
public:
    ScriptExecutionContext(
        VariableStore& globals,
        VariableStore& instanceVariables,
        ScriptFrame& frame,
        std::optional<ScenarioResumeInput>* resumeInput = nullptr) noexcept
        : m_globals(globals)
        , m_instanceVariables(instanceVariables)
        , m_frame(frame)
        , m_resumeInput(resumeInput)
    {
    }

    const ScenarioResumeInput* resumeInput() const noexcept
    {
        return m_resumeInput && m_resumeInput->has_value()
            ? &m_resumeInput->value() : nullptr;
    }

    std::optional<ScenarioResumeInput> takeResumeInput()
    {
        if (!m_resumeInput || !m_resumeInput->has_value())
            return std::nullopt;

        auto input = std::move(*m_resumeInput);
        m_resumeInput->reset();
        return input;
    }

    const ScriptValue* find(std::string_view name) const
    {
        if (const auto* value = m_frame.m_locals.find(name))
            return value;

        if (const auto* value = m_frame.m_arguments.find(name))
            return value;

        if (const auto* value = m_instanceVariables.find(name))
            return value;

        return m_globals.find(name);
    }

    bool assign(VariableScope scope, std::string_view name, ScriptValue value)
    {
        switch (scope)
        {
        case VariableScope::Global:
            return m_globals.set(name, std::move(value));
        case VariableScope::Instance:
            return m_instanceVariables.set(name, std::move(value));
        case VariableScope::Local:
            return m_frame.m_locals.set(name, std::move(value));
        }

        return false;
    }

    bool erase(VariableScope scope, std::string_view name)
    {
        switch (scope)
        {
        case VariableScope::Global:
            return m_globals.erase(name);
        case VariableScope::Instance:
            return m_instanceVariables.erase(name);
        case VariableScope::Local:
            return m_frame.m_locals.erase(name);
        }

        return false;
    }

private:
    VariableStore& m_globals;
    VariableStore& m_instanceVariables;
    ScriptFrame& m_frame;
    std::optional<ScenarioResumeInput>* m_resumeInput = nullptr;
};
