#pragma once

#include "ScriptFrame.h"

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

// Serializable execution model; it deliberately contains no coroutine handles.
class ScriptExecutionStack final
{
public:
    bool push(ScriptFrame frame)
    {
        if (!frame.isValid())
            return false;

        m_frames.push_back(std::move(frame));
        return true;
    }

    std::optional<ScriptFrame> pop()
    {
        if (m_frames.empty())
            return std::nullopt;

        ScriptFrame frame = std::move(m_frames.back());
        m_frames.pop_back();
        return frame;
    }

    ScriptFrame* current() noexcept
    {
        return m_frames.empty() ? nullptr : &m_frames.back();
    }

    const ScriptFrame* current() const noexcept
    {
        return m_frames.empty() ? nullptr : &m_frames.back();
    }

    const std::vector<ScriptFrame>& frames() const noexcept
    {
        return m_frames;
    }

    bool restore(std::vector<ScriptFrame> frames)
    {
        for (const auto& frame : frames)
        {
            if (!frame.isValid())
                return false;
        }

        m_frames = std::move(frames);
        return true;
    }

    std::size_t depth() const noexcept
    {
        return m_frames.size();
    }

    bool empty() const noexcept
    {
        return m_frames.empty();
    }

    void clear() noexcept
    {
        m_frames.clear();
    }

private:
    std::vector<ScriptFrame> m_frames;
};
