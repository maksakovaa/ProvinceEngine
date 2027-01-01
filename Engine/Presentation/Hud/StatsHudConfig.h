#pragma once

#include "StatsHud.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

struct StatsHudMetricDefinition
{
    std::string label;
    int order = 0;
    bool visible = true;
};

class StatsHudConfig
{
public:
    StatsHudConfig()
    {
        definePrimary("food", {"Food", 10, true});
        definePrimary("water", {"Water", 20, true});
        definePrimary("energy", {"Energy", 30, true});
        definePrimary("health", {"Health", 40, true});
        definePrimary("mood", {"Mood", 50, true});
    }

    void definePrimary(std::string id, StatsHudMetricDefinition definition)
    {
        if (!id.empty())
            m_primaryDefinitions.insert_or_assign(
                std::move(id), std::move(definition));
    }

    void defineAdditional(std::string id, StatsHudMetricDefinition definition)
    {
        if (!id.empty())
            m_additionalDefinitions.insert_or_assign(
                std::move(id), std::move(definition));
    }

    void setSectionTitles(std::string primary, std::string additional)
    {
        m_primarySectionTitle = std::move(primary);
        m_additionalSectionTitle = std::move(additional);
    }

    const std::string& primarySectionTitle() const noexcept
    {
        return m_primarySectionTitle;
    }

    const std::string& additionalSectionTitle() const noexcept
    {
        return m_additionalSectionTitle;
    }

    StatsHudMetric primaryMetric(std::string id, StatsHudMetricValue value) const
    {
        return resolve(m_primaryDefinitions, std::move(id), std::move(value));
    }

    StatsHudMetric additionalMetric(std::string id, StatsHudMetricValue value) const
    {
        return resolve(m_additionalDefinitions, std::move(id), std::move(value));
    }

    static std::string fallbackLabel(std::string_view id)
    {
        std::string label;
        label.reserve(id.size());
        bool capitalize = true;

        for (const char character : id)
        {
            if (character == '_' || character == '-' || character == '.')
            {
                if (!label.empty() && label.back() != ' ')
                    label.push_back(' ');
                capitalize = true;
                continue;
            }

            if (capitalize && character >= 'a' && character <= 'z')
                label.push_back(static_cast<char>(character - 'a' + 'A'));
            else
                label.push_back(character);
            capitalize = false;
        }

        return label.empty() ? std::string("Unknown") : label;
    }

private:
    static StatsHudMetric resolve(
        const std::unordered_map<std::string, StatsHudMetricDefinition>& definitions,
        std::string id,
        StatsHudMetricValue value)
    {
        const auto found = definitions.find(id);
        if (found == definitions.end())
        {
            const auto label = fallbackLabel(id);
            return {std::move(id), label, std::move(value), 1000, true};
        }

        return {
            std::move(id),
            found->second.label,
            std::move(value),
            found->second.order,
            found->second.visible
        };
    }

    std::unordered_map<std::string, StatsHudMetricDefinition> m_primaryDefinitions;
    std::unordered_map<std::string, StatsHudMetricDefinition> m_additionalDefinitions;
    std::string m_primarySectionTitle = "Needs and condition";
    std::string m_additionalSectionTitle = "Additional attributes";
};
