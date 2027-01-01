#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// A derived character indicator prepared by gameplay/presentation integration.
// It is deliberately separate from CharacterEffect: statuses have no duration
// or stacking semantics and are not persisted as active effects.
struct CharacterStatus
{
    std::string id;
    std::string icon;
    std::string tooltip;
    int order = 0;
    bool visible = true;
};

class CharacterStatusList
{
public:
    void add(CharacterStatus status)
    {
        if (status.id.empty() || status.tooltip.empty())
            return;

        const auto found = std::find_if(
            m_statuses.begin(), m_statuses.end(),
            [&status](const CharacterStatus& current) {
                return current.id == status.id;
            });
        if (found != m_statuses.end())
            *found = std::move(status);
        else
            m_statuses.push_back(std::move(status));
    }

    const std::vector<CharacterStatus>& all() const noexcept
    {
        return m_statuses;
    }

    std::vector<CharacterStatus> visibleInDisplayOrder() const
    {
        std::vector<CharacterStatus> result;
        result.reserve(m_statuses.size());
        for (const auto& status : m_statuses)
        {
            if (status.visible)
                result.push_back(status);
        }
        std::stable_sort(
            result.begin(), result.end(),
            [](const CharacterStatus& left, const CharacterStatus& right) {
                return left.order < right.order;
            });
        return result;
    }

    bool contains(std::string_view id) const noexcept
    {
        return std::any_of(
            m_statuses.begin(), m_statuses.end(),
            [id](const CharacterStatus& status) { return status.id == id; });
    }

private:
    std::vector<CharacterStatus> m_statuses;
};
