#pragma once

#include "ScriptValue.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

// A case-insensitive (ASCII) store for script variable identifiers.
// Values remain typed: numeric and string variables are not conflated.
class VariableStore final
{
public:
    using Map = std::unordered_map<std::string, ScriptValue>;

    const ScriptValue* find(std::string_view name) const
    {
        if (name.empty())
            return nullptr;

        const auto it = m_values.find(normalize(name));
        return it == m_values.end() ? nullptr : &it->second;
    }

    bool set(std::string_view name, ScriptValue value)
    {
        if (name.empty())
            return false;

        m_values.insert_or_assign(normalize(name), std::move(value));
        return true;
    }

    bool erase(std::string_view name)
    {
        if (name.empty())
            return false;

        return m_values.erase(normalize(name)) != 0;
    }

    std::size_t size() const noexcept
    {
        return m_values.size();
    }

    bool empty() const noexcept
    {
        return m_values.empty();
    }

    const Map& values() const noexcept
    {
        return m_values;
    }

private:
    static std::string normalize(std::string_view name)
    {
        std::string result;
        result.reserve(name.size());

        for (const unsigned char ch : name)
        {
            if (ch >= 'A' && ch <= 'Z')
                result.push_back(static_cast<char>(ch - 'A' + 'a'));
            else
                result.push_back(static_cast<char>(ch));
        }

        return result;
    }

    Map m_values;
};
