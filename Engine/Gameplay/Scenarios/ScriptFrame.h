#pragma once

#include "VariableStore.h"

#include <string>
#include <string_view>
#include <utility>

class ScriptFrame final
{
public:
    ScriptFrame() = default;

    explicit ScriptFrame(VariableStore arguments)
        : m_arguments(std::move(arguments))
    {
    }

    ScriptFrame(
        std::string scenarioId,
        std::string fragmentId,
        std::string returnPointId = {},
        VariableStore arguments = {},
        VariableStore locals = {})
        : m_scenarioId(std::move(scenarioId))
        , m_fragmentId(std::move(fragmentId))
        , m_returnPointId(std::move(returnPointId))
        , m_arguments(std::move(arguments))
        , m_locals(std::move(locals))
    {
    }

    const std::string& scenarioId() const noexcept { return m_scenarioId; }
    const std::string& fragmentId() const noexcept { return m_fragmentId; }
    const std::string& returnPointId() const noexcept { return m_returnPointId; }

    bool isValid() const noexcept
    {
        return !m_scenarioId.empty() && !m_fragmentId.empty();
    }

    const VariableStore& arguments() const noexcept { return m_arguments; }
    const VariableStore& locals() const noexcept { return m_locals; }

private:
    friend class ScriptExecutionContext;
    friend class ScenarioRuntime;

    std::string m_scenarioId;
    std::string m_fragmentId;
    // The continuation in the caller to resume after this frame returns.
    std::string m_returnPointId;
    VariableStore m_arguments;
    VariableStore m_locals;
};
