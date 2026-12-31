#pragma once

#include "SaveError.h"

#include <initializer_list>
#include <utility>
#include <vector>

// A successful result contains no errors.
// A failed result always contains at least one error.
class SaveOperationResult final
{
public:
    SaveOperationResult() = default;

    explicit SaveOperationResult(std::vector<SaveError> errors)
        : m_errors(std::move(errors))
    {
    }

    SaveOperationResult(std::initializer_list<SaveError> errors)
        : m_errors(errors)
    {
    }

    bool succeeded() const noexcept
    {
        return m_errors.empty();
    }

    const std::vector<SaveError>& errors() const noexcept
    {
        return m_errors;
    }

private:
    std::vector<SaveError> m_errors;
};
