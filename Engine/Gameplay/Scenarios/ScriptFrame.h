#pragma once

#include "VariableStore.h"

#include <utility>

class ScriptFrame final
{
public:
    ScriptFrame() = default;

    explicit ScriptFrame(VariableStore arguments)
        : m_arguments(std::move(arguments))
    {
    }

    const VariableStore& arguments() const noexcept
    {
        return m_arguments;
    }

    const VariableStore& locals() const noexcept
    {
        return m_locals;
    }

private:
    friend class ScriptExecutionContext;

    VariableStore m_arguments;
    VariableStore m_locals;
};
