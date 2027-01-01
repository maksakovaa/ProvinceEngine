#pragma once

#include "../Layout/GameScreenLayout.h"
#include "../../Core/GameState/CharacterEffect.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

struct CharacterEffectPresentation
{
    std::string id;
    std::string icon;
    std::string title;
    std::string tooltip;
};

class CharacterEffectsOverlayConfig
{
public:
    void define(std::string id, CharacterEffectPresentation presentation)
    {
        if (id.empty())
            return;
        presentation.id = id;
        m_definitions.insert_or_assign(std::move(id), std::move(presentation));
    }

    CharacterEffectPresentation resolve(const CharacterEffect& effect) const
    {
        const auto found = m_definitions.find(effect.id);
        if (found != m_definitions.end())
            return found->second;

        const auto label = fallbackLabel(effect.id);
        return {effect.id, "?", label, label};
    }

    static std::string fallbackLabel(std::string_view id)
    {
        std::string result;
        result.reserve(id.size());
        bool capitalize = true;
        for (const char ch : id)
        {
            if (ch == '_' || ch == '-' || ch == '.')
            {
                if (!result.empty() && result.back() != ' ')
                    result.push_back(' ');
                capitalize = true;
            }
            else
            {
                result.push_back(capitalize && ch >= 'a' && ch <= 'z'
                    ? static_cast<char>(ch - 'a' + 'A') : ch);
                capitalize = false;
            }
        }
        return result.empty() ? std::string("Unknown effect") : result;
    }

private:
    std::unordered_map<std::string, CharacterEffectPresentation> m_definitions;
};

struct CharacterEffectOverlayItem
{
    CharacterEffectPresentation presentation;
    int stacks = 1;
    int remainingGameMinutes = -1;
};

class CharacterEffectsOverlay
{
public:
    static constexpr int iconSize = 32;
    static constexpr int iconGap = 8;
    static constexpr int inset = 12;

    static std::vector<CharacterEffectOverlayItem> buildItems(
        const std::vector<CharacterEffect>& effects,
        const CharacterEffectsOverlayConfig& config)
    {
        std::vector<CharacterEffectOverlayItem> result;
        result.reserve(effects.size());
        for (const auto& effect : effects)
        {
            result.push_back({
                config.resolve(effect),
                effect.stacks,
                effect.remainingGameMinutes.value_or(-1)
            });
        }
        return result;
    }

    static ScreenRect iconBounds(const ScreenRect& viewport, std::size_t index) noexcept
    {
        return {
            viewport.x + inset,
            viewport.y + inset + static_cast<int>(index) * (iconSize + iconGap),
            iconSize,
            iconSize
        };
    }

    static std::optional<std::size_t> hitTest(
        const ScreenRect& viewport,
        const std::vector<CharacterEffectOverlayItem>& items,
        int mouseX,
        int mouseY,
        bool visible) noexcept
    {
        if (!visible)
            return std::nullopt;

        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const auto bounds = iconBounds(viewport, i);
            if (bounds.right() > viewport.right()
                || bounds.bottom() > viewport.bottom())
                continue;
            if (mouseX >= bounds.x && mouseX < bounds.right()
                && mouseY >= bounds.y && mouseY < bounds.bottom())
                return i;
        }
        return std::nullopt;
    }

    static void render(
        SDL_Renderer* renderer,
        const ScreenRect& viewport,
        const std::vector<CharacterEffectOverlayItem>& items,
        bool visible,
        std::optional<std::size_t> hoveredIndex = std::nullopt)
    {
        if (!renderer || !visible)
            return;

        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const auto bounds = iconBounds(viewport, i);
            if (bounds.bottom() > viewport.bottom() || bounds.right() > viewport.right())
                continue;

            const SDL_FRect rect{
                static_cast<float>(bounds.x), static_cast<float>(bounds.y),
                static_cast<float>(bounds.width), static_cast<float>(bounds.height)
            };
            SDL_SetRenderDrawColor(
                renderer,
                hoveredIndex == i ? 105 : 54,
                hoveredIndex == i ? 125 : 68,
                hoveredIndex == i ? 155 : 88,
                235);
            SDL_RenderFillRect(renderer, &rect);

            SDL_SetRenderDrawColor(renderer, 240, 244, 250, 255);
            const auto& icon = items[i].presentation.icon;
            const auto symbol = icon.empty() ? "?" : icon.substr(0, 3);
            SDL_RenderDebugText(
                renderer,
                static_cast<float>(bounds.x + 8),
                static_cast<float>(bounds.y + 10),
                symbol.c_str());
        }

        if (hoveredIndex && *hoveredIndex < items.size())
        {
            const auto& item = items[*hoveredIndex];
            const auto icon = iconBounds(viewport, *hoveredIndex);
            const auto tooltip = item.presentation.title + ": "
                + item.presentation.tooltip;
            const SDL_FRect tooltipRect{
                static_cast<float>(icon.right() + 8),
                static_cast<float>(icon.y),
                static_cast<float>(std::min(280, std::max(120,
                    static_cast<int>(tooltip.size()) * 8 + 16))),
                28.0f
            };
            SDL_SetRenderDrawColor(renderer, 20, 25, 34, 245);
            SDL_RenderFillRect(renderer, &tooltipRect);
            SDL_SetRenderDrawColor(renderer, 245, 247, 250, 255);
            SDL_RenderDebugText(
                renderer,
                tooltipRect.x + 8.0f,
                tooltipRect.y + 9.0f,
                tooltip.c_str());
        }
    }
};
