#pragma once

#include "SaveOperationResult.h"
#include "SaveSlotInfo.h"

#include <utility>
#include <vector>

class SaveSlotListResult final
{
public:
    SaveSlotListResult() = default;

    explicit SaveSlotListResult(std::vector<SaveSlotInfo> slots)
        : m_slots(std::move(slots))
    {
    }

    explicit SaveSlotListResult(SaveOperationResult result)
        : m_result(std::move(result))
    {
    }

    bool succeeded() const noexcept { return m_result.succeeded(); }
    const std::vector<SaveSlotInfo>& slots() const noexcept { return m_slots; }
    const std::vector<SaveError>& errors() const noexcept { return m_result.errors(); }

private:
    std::vector<SaveSlotInfo> m_slots;
    SaveOperationResult m_result;
};
